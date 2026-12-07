#ifndef QUICKPS_QUICKPS_H_
#define QUICKPS_QUICKPS_H_

#include <stdio.h>
#include <stdlib.h>

#include "libquickps/canvas/context.h"
#include "libquickps/canvas/facade.h"
#include "libquickps/qjs.h"
#include "libquickps/status.h"

namespace qps {

struct ImageSpec {
  const char* QPS_NONNULL id;
  const char* QPS_NONNULL path;
};

struct ScopeConfig {
  int width = 640;
  int height = 480;
  const ImageSpec* QPS_NULLABLE images = nullptr;
  size_t image_count = 0;
  OnDrawFn QPS_NULLABLE on_draw = nullptr;
  void* QPS_NULLABLE on_draw_user_data = nullptr;
};

class SvgText {
  char* QPS_NULLABLE ptr_;

 public:
  SvgText() : ptr_(nullptr) {}
  explicit SvgText(char* QPS_NULLABLE p) : ptr_(p) {}
  ~SvgText() { free(ptr_); }
  SvgText(const SvgText&) = delete;
  SvgText& operator=(const SvgText&) = delete;

  char* QPS_NULLABLE get() const { return ptr_; }
  const char* QPS_NULLABLE c_str() const { return ptr_; }
  bool ok() const { return ptr_ != nullptr; }

  void reset(char* QPS_NULLABLE p = nullptr) {
    if (ptr_ != p) {
      free(ptr_);
      ptr_ = p;
    }
  }

  void swap(SvgText& other) {
    char* tmp = ptr_;
    ptr_ = other.ptr_;
    other.ptr_ = tmp;
  }
};

class QuickPs {
  JSRuntime* QPS_NULLABLE rt_;
  JSContext* QPS_NULLABLE ctx_;
  JSValue paper_;
  JSValue canvas_ctor_;
  JSValue c2d_ctor_;
  JSValue create_canvas_fn_;

  QPS_NODISCARD qps::Status LoadPaperModule();
  QPS_NODISCARD qps::Status InjectPaperScope();

 public:
  QuickPs();
  ~QuickPs();
  QuickPs(const QuickPs&) = delete;
  QuickPs& operator=(const QuickPs&) = delete;

  QPS_NODISCARD qps::Status Init();
  void Terminate();

  JSContext& ctx() { return *ctx_; }
  void DumpError(FILE* QPS_NONNULL out) const;

  QPS_NODISCARD qps::Status RegisterImage(const char* QPS_NONNULL id,
                                          const char* QPS_NONNULL path);
  QPS_NODISCARD qps::Status CreateCanvas(int width, int height,
                                         JsValGuard& out_canvas);
  QPS_NODISCARD qps::Status DefineScope(const ScopeConfig& config,
                                        JsValGuard& out_canvas);
  QPS_NODISCARD qps::Status Setup(JsValGuard& canvas, JsValGuard& out_scope);
  QPS_NODISCARD qps::Status Compile(const char* QPS_NONNULL source,
                                    JsValGuard& out_code);
  QPS_NODISCARD qps::Status Execute(const JsValGuard& scope,
                                    const JsValGuard& code);
  QPS_NODISCARD qps::Status ExportSvg(const JsValGuard& scope,
                                      SvgText& out_svg);
};

}  // namespace qps

#endif  // QUICKPS_QUICKPS_H_
