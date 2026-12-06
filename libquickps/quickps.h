#ifndef QUICKPS_QUICKPS_H_
#define QUICKPS_QUICKPS_H_

#include <stdio.h>

#include "libquickps/canvas/context.h"
#include "libquickps/canvas/facade.h"
#include "libquickps/owned.h"
#include "libquickps/qjs.h"
#include "libquickps/status.h"

namespace qps {

struct ImageSpec {
  const char* id;
  const char* path;
};

struct ScopeConfig {
  int width = 640;
  int height = 480;
  const ImageSpec* images = nullptr;
  size_t image_count = 0;
  OnDrawFn on_draw = nullptr;
  void* on_draw_user_data = nullptr;
};

class QuickPs {
  JSRuntime* rt_;
  JSContext* ctx_;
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
  void DumpError(FILE* out) const;

  QPS_NODISCARD qps::Status RegisterImage(const char* id, const char* path);
  QPS_NODISCARD qps::Status CreateCanvas(int width, int height,
                                         JsValGuard& out_canvas);
  QPS_NODISCARD qps::Status DefineScope(const ScopeConfig& config,
                                        JsValGuard& out_canvas);
  QPS_NODISCARD qps::Status Setup(JsValGuard& canvas, JsValGuard& out_scope);
  QPS_NODISCARD qps::Status Compile(const char* source, JsValGuard& out_code);
  QPS_NODISCARD qps::Status Execute(const JsValGuard& scope,
                                    const JsValGuard& code);
  QPS_NODISCARD qps::Status ExportSvg(const JsValGuard& scope,
                                      OwnedBuf<char>& out_svg);
};

}  // namespace qps

#endif  // QUICKPS_QUICKPS_H_
