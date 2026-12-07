#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "libquickps/logger.h"
#include "libquickps/qjs.h"
#include "libquickps/quickps.h"

namespace {

const char* const kUsage =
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

const char* MatchOptArg(int argc, char** argv, int& idx, const char* short_opt,
                        const char* long_opt) {
  const char* arg = argv[idx];
  if (arg == nullptr) {
    return nullptr;
  }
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

class ScopedFile {
  FILE* fp_;

 public:
  explicit ScopedFile(FILE* fp) : fp_(fp) {}
  ~ScopedFile() {
    if (fp_ != nullptr) {
      fclose(fp_);
    }
  }
  ScopedFile(const ScopedFile&) = delete;
  ScopedFile& operator=(const ScopedFile&) = delete;

  FILE* get() const { return fp_; }
  bool ok() const { return fp_ != nullptr; }
};

class HeapStr {
  char* ptr_;

 public:
  HeapStr() : ptr_(nullptr) {}
  explicit HeapStr(char* p) : ptr_(p) {}
  ~HeapStr() { free(ptr_); }
  HeapStr(const HeapStr&) = delete;
  HeapStr& operator=(const HeapStr&) = delete;

  char* get() const { return ptr_; }
  bool ok() const { return ptr_ != nullptr; }
  char& operator[](size_t i) const { return ptr_[i]; }

  char* release() {
    char* out = ptr_;
    ptr_ = nullptr;
    return out;
  }

  void reset(char* p = nullptr) {
    if (ptr_ != p) {
      free(ptr_);
      ptr_ = p;
    }
  }

  bool grow(size_t new_cap) {
    char* next = static_cast<char*>(realloc(ptr_, new_cap));
    if (next == nullptr) {
      return false;
    }
    ptr_ = next;
    return true;
  }

  void swap(HeapStr& other) noexcept {
    char* tmp = ptr_;
    ptr_ = other.ptr_;
    other.ptr_ = tmp;
  }
};

struct OwnedImageSpec {
  char* id;
  char* path;
};

class ImageList {
  OwnedImageSpec* items_ = nullptr;
  size_t count_ = 0;
  size_t cap_ = 0;

 public:
  ImageList() = default;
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

  bool Add(const char* spec) {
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

    HeapStr id;
    HeapStr path;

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

bool HasSvgExtension(const char* path) {
  size_t len = strlen(path);
  return len >= 4 && strcmp(path + len - 4, ".svg") == 0;
}

bool FileExists(const char* path) {
  struct stat st;
  return stat(path, &st) == 0;
}

qps::Status ReadAllStream(FILE* fp, HeapStr& out) {
  out.reset();
  size_t cap = 4096u;
  size_t len = 0;
  HeapStr buf(static_cast<char*>(malloc(cap)));
  if (!buf.ok()) {
    return qps::kErrOom;
  }
  size_t n;
  while ((n = fread(buf.get() + len, 1u, cap - len - 1u, fp)) > 0) {
    len += n;
    if (cap - len - 1u == 0) {
      cap *= 2u;
      if (!buf.grow(cap)) {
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

void OnDrawCallback(qps::Canvas& cvs, void* user_data) {
  DrawCtx* dc = static_cast<DrawCtx*>(user_data);
  if (!HasSvgExtension(dc->output_path)) {
    if (!qps::CanvasWrite(cvs, dc->output_path)) {
      qps::LogError("Failed to write image file: %s", dc->output_path);
      dc->write_failed = true;
    }
  }
}

class ImageSpecBuf {
  qps::ImageSpec* ptr_ = nullptr;

 public:
  ImageSpecBuf() = default;
  ~ImageSpecBuf() { free(ptr_); }
  ImageSpecBuf(const ImageSpecBuf&) = delete;
  ImageSpecBuf& operator=(const ImageSpecBuf&) = delete;

  qps::ImageSpec* get() const { return ptr_; }
  bool ok() const { return ptr_ != nullptr; }
  qps::ImageSpec& operator[](size_t i) const { return ptr_[i]; }

  void reset(qps::ImageSpec* p = nullptr) {
    if (ptr_ != p) {
      free(ptr_);
      ptr_ = p;
    }
  }
};

bool RunCompiler(FILE* input, const char* output_path, int width, int height,
                 const ImageList& images) {
  for (size_t i = 0; i < images.size(); i++) {
    if (!FileExists(images[i].path)) {
      qps::LogError("Image file does not exist: %s", images[i].path);
      return false;
    }
  }

  HeapStr source;
  qps::Status err = ReadAllStream(input, source);
  if (err != qps::kOk) {
    qps::LogError("[%s] Failed to read input", qps::StatusName(err));
    return false;
  }

  qps::QuickPs qps;
  err = qps.Init();
  if (err != qps::kOk) {
    qps::LogError("[%s] Failed to initialize QuickPS", qps::StatusName(err));
    return false;
  }

  ImageSpecBuf specs;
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
  cfg.on_draw = OnDrawCallback;
  cfg.on_draw_user_data = &dc;

  qps::JsValGuard canvas(qps.ctx());
  qps::JsValGuard scope(qps.ctx());
  qps::JsValGuard code(qps.ctx());

  err = qps.DefineScope(cfg, canvas);
  if (err != qps::kOk) {
    qps::LogError("[%s] DefineScope failed", qps::StatusName(err));
    qps.DumpError(stderr);
    return false;
  }

  err = qps.Setup(canvas, scope);
  if (err != qps::kOk) {
    qps::LogError("[%s] setup failed", qps::StatusName(err));
    qps.DumpError(stderr);
    return false;
  }

  err = qps.Compile(source.get(), code);
  if (err != qps::kOk) {
    qps::LogError("[%s] compile failed", qps::StatusName(err));
    qps.DumpError(stderr);
    return false;
  }

  err = qps.Execute(scope, code);
  if (err != qps::kOk) {
    qps::LogError("[%s] execute failed", qps::StatusName(err));
    qps.DumpError(stderr);
    return false;
  }

  if (dc.write_failed) {
    return false;
  }

  if (HasSvgExtension(output_path)) {
    qps::SvgText svg;
    err = qps.ExportSvg(scope, svg);
    if (err != qps::kOk) {
      qps::LogError("[%s] ExportSvg failed", qps::StatusName(err));
      qps.DumpError(stderr);
      return false;
    }
    ScopedFile out(fopen(output_path, "wb"));
    if (!out.ok()) {
      qps::LogError("Failed to open output file: %s", output_path);
      return false;
    }
    fputs(svg.c_str(), out.get());
  }

  return true;
}

}  // namespace

int main(int argc, char** argv) {
  int width = 640;
  int height = 480;
  const char* input_path = "-";
  const char* output_path = nullptr;
  ImageList images;

  for (int i = 1; i < argc; i++) {
    const char* arg = argv[i];

    if (strncmp(arg, "--img:", 6) == 0) {
      images.Add(arg + 6);
      continue;
    }
    if (strcmp(arg, "-h") == 0 || strcmp(arg, "--help") == 0) {
      fputs(kUsage, stdout);
      return EXIT_SUCCESS;
    }
    if (strcmp(arg, "--verbose") == 0) {
      qps::SetLogLevel(qps::LogLevel::kDebug);
      continue;
    }
    if (const char* val = MatchOptArg(argc, argv, i, "-i", "--input");
        val != nullptr) {
      input_path = val;
      continue;
    }
    if (const char* val = MatchOptArg(argc, argv, i, "-o", "--output");
        val != nullptr) {
      output_path = val;
      continue;
    }
    if (const char* val = MatchOptArg(argc, argv, i, "-I", "--image");
        val != nullptr) {
      images.Add(val);
      continue;
    }
    if (const char* val = MatchOptArg(argc, argv, i, "-s", "--size");
        val != nullptr) {
      if (sscanf(val, "%dx%d", &width, &height) != 2 || width <= 0 ||
          height <= 0 || width > qps::kMaxCanvasDim ||
          height > qps::kMaxCanvasDim) {
        fputs(kUsage, stdout);
        return EXIT_SUCCESS;
      }
      continue;
    }
    fputs(kUsage, stdout);
    return EXIT_SUCCESS;
  }

  if (output_path == nullptr || output_path[0] == '\0') {
    qps::LogError("Output file path (-o, --output) is required.");
    return EXIT_FAILURE;
  }

  bool ok = false;
  if (strcmp(input_path, "-") == 0) {
    ok = RunCompiler(stdin, output_path, width, height, images);
  } else {
    ScopedFile fp(fopen(input_path, "rb"));
    if (!fp.ok()) {
      qps::LogError("Failed to open input file: %s", input_path);
      return EXIT_FAILURE;
    }
    ok = RunCompiler(fp.get(), output_path, width, height, images);
  }

  return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
