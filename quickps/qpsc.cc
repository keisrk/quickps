#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "libquickps/logger.h"
#include "libquickps/owned.h"
#include "libquickps/qjs.h"
#include "libquickps/quickps.h"

static const char* kUsage =
    "qpsc PaperScript compiler\n"
    "\n"
    "-h,--help    Prints this help message.\n"
    "-i,--input   Input JS file path. Its content should be a valid "
    "PaperScript.\n"
    "             If absent or specified as \"--input -\", reads from stdin.\n"
    "-o,--output  Output image file path (required). Supported file extensions "
    "are .png, .svg.\n"
    "-s,--size    Geometry width and height of image. Defaults to "
    "\"640x480\".\n"
    "-I,--image   Pre-load image for document.getElementById(id) in the format "
    "\"id=path\"\n"
    "             (or \"path\", where id defaults to the file stem). Can be "
    "repeated.\n"
    "             Also supports --img:<id>=<path> syntax.\n"
    "--verbose    Enable verbose debug logging.\n";

static const char* match_opt_arg(int argc, char** argv, int& idx,
                                 const char* short_opt, const char* long_opt) {
  const char* arg = argv[idx];
  size_t long_len = strlen(long_opt);
  if (strcmp(arg, short_opt) == 0 || strcmp(arg, long_opt) == 0) {
    if (idx + 1 < argc) {
      return argv[++idx];
    }
    return nullptr;
  }
  if (strncmp(arg, long_opt, long_len) == 0 && arg[long_len] == '=') {
    return arg + long_len + 1;
  }
  return nullptr;
}

struct OwnedImageSpec {
  char* id;
  char* path;
};

class ImageList {
  OwnedImageSpec* items_;
  size_t count_;
  size_t cap_;

 public:
  ImageList() : items_(nullptr), count_(0), cap_(0) {}
  ~ImageList() {
    for (size_t i = 0; i < count_; i++) {
      free(items_[i].id);
      free(items_[i].path);
    }
    free(items_);
  }
  ImageList(const ImageList&) = delete;
  ImageList& operator=(const ImageList&) = delete;

  size_t size() const { return count_; }
  const OwnedImageSpec& operator[](size_t i) const { return items_[i]; }

  bool add(const char* spec) {
    if (count_ == cap_) {
      size_t new_cap = cap_ == 0 ? 8u : cap_ * 2u;
      OwnedImageSpec* next = static_cast<OwnedImageSpec*>(
          realloc(items_, new_cap * sizeof(OwnedImageSpec)));
      if (next == nullptr) {
        return false;
      }
      items_ = next;
      cap_ = new_cap;
    }

    qps::OwnedBuf<char> id;
    qps::OwnedBuf<char> path;

    const char* eq = strchr(spec, '=');
    if (eq != nullptr) {
      size_t id_len = static_cast<size_t>(eq - spec);
      id.reset(static_cast<char*>(malloc(id_len + 1u)));
      if (!id.ok()) return false;
      memcpy(id.get(), spec, id_len);
      id[id_len] = '\0';

      size_t path_len = strlen(eq + 1);
      path.reset(static_cast<char*>(malloc(path_len + 1u)));
      if (!path.ok()) return false;
      memcpy(path.get(), eq + 1, path_len + 1u);
    } else {
      const char* slash = strrchr(spec, '/');
      const char* base = slash != nullptr ? slash + 1 : spec;
      const char* dot = strrchr(base, '.');
      size_t stem_len =
          dot != nullptr ? static_cast<size_t>(dot - base) : strlen(base);
      id.reset(static_cast<char*>(malloc(stem_len + 1u)));
      if (!id.ok()) return false;
      memcpy(id.get(), base, stem_len);
      id[stem_len] = '\0';

      size_t path_len = strlen(spec);
      path.reset(static_cast<char*>(malloc(path_len + 1u)));
      if (!path.ok()) return false;
      memcpy(path.get(), spec, path_len + 1u);
    }

    items_[count_].id = id.release();
    items_[count_].path = path.release();
    count_++;
    return true;
  }
};

static bool has_svg_extension(const char* path) {
  size_t len = strlen(path);
  return len >= 4 && strcmp(path + len - 4, ".svg") == 0;
}

static bool file_exists(const char* path) {
  struct stat st;
  return stat(path, &st) == 0;
}

static qps::Status read_all_stream(FILE* fp, qps::OwnedBuf<char>& out) {
  out.reset();
  size_t cap = 4096u;
  size_t len = 0;
  qps::OwnedBuf<char> buf(static_cast<char*>(malloc(cap)));
  if (!buf.ok()) {
    return qps::kErrOom;
  }
  size_t n;
  while ((n = fread(buf.get() + len, 1u, cap - len - 1u, fp)) > 0) {
    len += n;
    if (cap - len - 1u == 0) {
      cap *= 2u;
      if (!buf.reallocate(cap)) {
        return qps::kErrOom;
      }
    }
  }
  if (ferror(fp)) {
    return qps::kCliErrInputRead;
  }
  buf[len] = '\0';
  out.swap(buf);
  return qps::kOk;
}

struct DrawCtx {
  const char* output_path;
  bool write_failed;
};

static void on_draw_callback(qps_canvas_t* cvs, void* user_data) {
  DrawCtx* dc = static_cast<DrawCtx*>(user_data);
  if (!has_svg_extension(dc->output_path)) {
    if (!qps_canvas_write(cvs, dc->output_path)) {
      qps::LogError("Failed to write image file: %s", dc->output_path);
      dc->write_failed = true;
    }
  }
}

static bool run_compiler(FILE* input, const char* output_path, int width,
                         int height, const ImageList& images) {
  for (size_t i = 0; i < images.size(); i++) {
    if (!file_exists(images[i].path)) {
      qps::LogError("Image file does not exist: %s", images[i].path);
      return false;
    }
  }

  qps::OwnedBuf<char> source;
  qps::Status err = read_all_stream(input, source);
  if (err != qps::kOk) {
    qps::LogError("[%s] Failed to read input", qps::StatusName(err));
    return false;
  }

  qps::QuickPs qps;
  err = qps.init();
  if (err != qps::kOk) {
    qps::LogError("[%s] Failed to initialize QuickPS", qps::StatusName(err));
    return false;
  }

  qps::OwnedBuf<qps::ImageSpec> specs;
  if (images.size() > 0) {
    specs.reset(static_cast<qps::ImageSpec*>(
        malloc(images.size() * sizeof(qps::ImageSpec))));
    if (!specs.ok()) {
      qps::LogError("Out of memory");
      return false;
    }
    for (size_t i = 0; i < images.size(); i++) {
      specs[i].id = images[i].id;
      specs[i].path = images[i].path;
    }
  }

  DrawCtx dc;
  dc.output_path = output_path;
  dc.write_failed = false;

  qps::ScopeConfig cfg;
  cfg.width = width;
  cfg.height = height;
  cfg.images = specs.get();
  cfg.image_count = images.size();
  cfg.on_draw = on_draw_callback;
  cfg.on_draw_user_data = &dc;

  qps::JsValGuard canvas(qps.ctx());
  qps::JsValGuard scope(qps.ctx());
  qps::JsValGuard code(qps.ctx());

  err = qps.define_scope(cfg, canvas);
  if (err != qps::kOk) {
    qps::LogError("[%s] define_scope failed", qps::StatusName(err));
    qps.dump_error(stderr);
    return false;
  }

  err = qps.setup(canvas, scope);
  if (err != qps::kOk) {
    qps::LogError("[%s] setup failed", qps::StatusName(err));
    qps.dump_error(stderr);
    return false;
  }

  err = qps.compile(source.get(), code);
  if (err != qps::kOk) {
    qps::LogError("[%s] compile failed", qps::StatusName(err));
    qps.dump_error(stderr);
    return false;
  }

  err = qps.execute(scope, code);
  if (err != qps::kOk) {
    qps::LogError("[%s] execute failed", qps::StatusName(err));
    qps.dump_error(stderr);
    return false;
  }

  if (dc.write_failed) {
    return false;
  }

  if (has_svg_extension(output_path)) {
    qps::OwnedBuf<char> svg;
    err = qps.export_svg(scope, svg);
    if (err != qps::kOk) {
      qps::LogError("[%s] export_svg failed", qps::StatusName(err));
      qps.dump_error(stderr);
      return false;
    }
    qps::OwnedFile out(fopen(output_path, "wb"));
    if (!out.ok()) {
      qps::LogError("Failed to open output file: %s", output_path);
      return false;
    }
    fputs(svg.get(), out.get());
  }

  return true;
}

int main(int argc, char** argv) {
  int width = 640;
  int height = 480;
  const char* input_path = "-";
  const char* output_path = nullptr;
  ImageList images;

  for (int i = 1; i < argc; i++) {
    const char* arg = argv[i];
    const char* val = nullptr;

    if (strncmp(arg, "--img:", 6) == 0) {
      images.add(arg + 6);
    } else if (strcmp(arg, "-h") == 0 || strcmp(arg, "--help") == 0) {
      fputs(kUsage, stdout);
      return EXIT_SUCCESS;
    } else if (strcmp(arg, "--verbose") == 0) {
      qps::SetLogLevel(qps::LogLevel::kDebug);
    } else if ((val = match_opt_arg(argc, argv, i, "-i", "--input")) !=
               nullptr) {
      input_path = val;
    } else if ((val = match_opt_arg(argc, argv, i, "-o", "--output")) !=
               nullptr) {
      output_path = val;
    } else if ((val = match_opt_arg(argc, argv, i, "-I", "--image")) !=
               nullptr) {
      images.add(val);
    } else if ((val = match_opt_arg(argc, argv, i, "-s", "--size")) !=
               nullptr) {
      if (!(sscanf(val, "%dx%d", &width, &height) == 2 && width > 0 &&
            height > 0 && width <= QPS_MAX_CANVAS_DIM &&
            height <= QPS_MAX_CANVAS_DIM)) {
        fputs(kUsage, stdout);
        return EXIT_SUCCESS;
      }
    } else {
      fputs(kUsage, stdout);
      return EXIT_SUCCESS;
    }
  }

  if (output_path == nullptr || output_path[0] == '\0') {
    qps::LogError("Output file path (-o, --output) is required.");
    return EXIT_FAILURE;
  }

  bool ok = false;
  if (strcmp(input_path, "-") == 0) {
    ok = run_compiler(stdin, output_path, width, height, images);
  } else {
    qps::OwnedFile fp(fopen(input_path, "rb"));
    if (!fp.ok()) {
      qps::LogError("Failed to open input file: %s", input_path);
      return EXIT_FAILURE;
    }
    ok = run_compiler(fp.get(), output_path, width, height, images);
  }

  return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
