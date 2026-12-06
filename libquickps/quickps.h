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
  qps_on_draw_fn on_draw = nullptr;
  void* on_draw_user_data = nullptr;
};

class QuickPs {
  JSRuntime* rt_;
  JSContext* ctx_;
  JSValue paper_;
  JSValue canvas_ctor_;
  JSValue c2d_ctor_;
  JSValue create_canvas_fn_;

  QPS_NODISCARD qps::Status load_paper_module();
  QPS_NODISCARD qps::Status inject_paper_scope();

 public:
  QuickPs();
  ~QuickPs();
  QuickPs(const QuickPs&) = delete;
  QuickPs& operator=(const QuickPs&) = delete;

  QPS_NODISCARD qps::Status init();
  void terminate();

  JSContext& ctx() { return *ctx_; }
  void dump_error(FILE* out) const;

  QPS_NODISCARD qps::Status register_image(const char* id, const char* path);
  QPS_NODISCARD qps::Status create_canvas(int width, int height,
                                          JsValGuard& out_canvas);
  QPS_NODISCARD qps::Status define_scope(const ScopeConfig& config,
                                         JsValGuard& out_canvas);
  QPS_NODISCARD qps::Status setup(JsValGuard& canvas, JsValGuard& out_scope);
  QPS_NODISCARD qps::Status compile(const char* source, JsValGuard& out_code);
  QPS_NODISCARD qps::Status execute(const JsValGuard& scope,
                                    const JsValGuard& code);
  QPS_NODISCARD qps::Status export_svg(const JsValGuard& scope,
                                       OwnedBuf<char>& out_svg);
};

}  // namespace qps

#endif  // QUICKPS_QUICKPS_H_
