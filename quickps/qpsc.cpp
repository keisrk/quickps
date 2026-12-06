#include <libquickps/logger.h>
#include <libquickps/quickps.h>
#include <libquickps/raii.hpp>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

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
      size_t stem_len = dot != nullptr ? static_cast<size_t>(dot - base)
                                       : strlen(base);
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

class QpsGuard {
  qps_t qps_;
  bool ok_;

 public:
  QpsGuard() : qps_(), ok_(false) {
    memset(&qps_, 0, sizeof(qps_));
    ok_ = qps_init(&qps_);
  }
  ~QpsGuard() {
    if (ok_) {
      qps_terminate(&qps_);
    }
  }
  QpsGuard(const QpsGuard&) = delete;
  QpsGuard& operator=(const QpsGuard&) = delete;

  bool ok() const { return ok_; }
  qps_t* raw() { return &qps_; }
  JSRuntime* rt() const { return qps_.rt; }
  JSContext* ctx() const { return qps_.ctx; }
};

class JsValGuard {
  JSContext* ctx_;
  JSValue val_;

 public:
  explicit JsValGuard(JSContext* ctx) : ctx_(ctx), val_() {
    val_.u.uint64 = 0;
    val_.tag = JS_TAG_UNDEFINED;
  }
  ~JsValGuard() {
    if (ctx_ != nullptr) {
      JS_FreeValue(ctx_, val_);
    }
  }
  JsValGuard(const JsValGuard&) = delete;
  JsValGuard& operator=(const JsValGuard&) = delete;

  JSValue* slot() { return &val_; }
  JSValue get() const { return val_; }
};

static bool has_svg_extension(const char* path) {
  size_t len = strlen(path);
  return len >= 4 && strcmp(path + len - 4, ".svg") == 0;
}

static bool file_exists(const char* path) {
  struct stat st;
  return stat(path, &st) == 0;
}

static char* read_all_stream(FILE* fp) {
  size_t cap = 4096u;
  size_t len = 0;
  qps::OwnedBuf<char> buf(static_cast<char*>(malloc(cap)));
  if (!buf.ok()) {
    return nullptr;
  }
  size_t n;
  while ((n = fread(buf.get() + len, 1u, cap - len - 1u, fp)) > 0) {
    len += n;
    if (cap - len - 1u == 0) {
      cap *= 2u;
      char* nb = static_cast<char*>(realloc(buf.get(), cap));
      if (nb == nullptr) {
        return nullptr;
      }
      (void)buf.release();
      buf.reset(nb);
    }
  }
  buf[len] = '\0';
  return buf.release();
}

struct DrawCtx {
  const char* output_path;
  bool write_failed;
};

static void on_draw_callback(qps_canvas_t* cvs, void* user_data) {
  DrawCtx* dc = static_cast<DrawCtx*>(user_data);
  if (!has_svg_extension(dc->output_path)) {
    if (!qps_canvas_write(cvs, dc->output_path)) {
      qps_log_error("Failed to write image file: %s", dc->output_path);
      dc->write_failed = true;
    }
  }
}

static bool run_compiler(FILE* input, const char* output_path, int width,
                         int height, const ImageList& images) {
  for (size_t i = 0; i < images.size(); i++) {
    if (!file_exists(images[i].path)) {
      qps_log_error("Image file does not exist: %s", images[i].path);
      return false;
    }
  }

  qps::OwnedBuf<char> source(read_all_stream(input));
  if (!source.ok()) {
    qps_log_error("Failed to read input");
    return false;
  }

  QpsGuard qps;
  if (!qps.ok()) {
    qps_log_error("Failed to initialize QuickPS");
    return false;
  }
  JS_SetMaxStackSize(qps.rt(), 2u * 1024u * 1024u);

  qps::OwnedBuf<qps_image_spec_t> specs;
  if (images.size() > 0) {
    specs.reset(static_cast<qps_image_spec_t*>(
        malloc(images.size() * sizeof(qps_image_spec_t))));
    if (!specs.ok()) {
      qps_log_error("Out of memory");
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

  qps_scope_config_t cfg;
  memset(&cfg, 0, sizeof(cfg));
  cfg.width = width;
  cfg.height = height;
  cfg.images = specs.get();
  cfg.image_count = images.size();
  cfg.on_draw = on_draw_callback;
  cfg.on_draw_user_data = &dc;

  JSValue canvas;
  canvas.u.uint64 = 0;
  canvas.tag = JS_TAG_UNDEFINED;
  JsValGuard scope(qps.ctx());
  JsValGuard code(qps.ctx());

  if (!qps_define_scope(qps.raw(), &cfg, &canvas) ||
      !qps_setup(qps.raw(), canvas, scope.slot()) ||
      !qps_compile(qps.raw(), source.get(), code.slot()) ||
      !qps_execute(qps.raw(), scope.get(), code.get())) {
    qps_dump_error(qps.ctx(), stderr);
    return false;
  }

  if (dc.write_failed) {
    return false;
  }

  if (has_svg_extension(output_path)) {
    char* raw_svg = nullptr;
    if (!qps_export_svg(qps.raw(), scope.get(), &raw_svg)) {
      qps_dump_error(qps.ctx(), stderr);
      return false;
    }
    qps::OwnedBuf<char> svg(raw_svg);
    qps::OwnedFile out(fopen(output_path, "wb"));
    if (!out.ok()) {
      qps_log_error("Failed to open output file: %s", output_path);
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
      qps_log_set_level(QPS_LOG_DEBUG);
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
    qps_log_error("Output file path (-o, --output) is required.");
    return EXIT_FAILURE;
  }

  bool ok = false;
  if (strcmp(input_path, "-") == 0) {
    ok = run_compiler(stdin, output_path, width, height, images);
  } else {
    qps::OwnedFile fp(fopen(input_path, "rb"));
    if (!fp.ok()) {
      qps_log_error("Failed to open input file: %s", input_path);
      return EXIT_FAILURE;
    }
    ok = run_compiler(fp.get(), output_path, width, height, images);
  }

  return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
