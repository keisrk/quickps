#ifndef QUICKPS_QUICKPS_HPP_
#define QUICKPS_QUICKPS_HPP_

#include <libquickps/canvas/context.h>
#include <libquickps/canvas/facade.h>
#include <libquickps/status.h>
#include <stdio.h>

#include <libquickps/owned.hpp>
#include <libquickps/qjs.hpp>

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

  QPS_NODISCARD qps_status_t load_paper_module();
  QPS_NODISCARD qps_status_t inject_paper_scope();

 public:
  QuickPs();
  ~QuickPs();
  QuickPs(const QuickPs&) = delete;
  QuickPs& operator=(const QuickPs&) = delete;

  QPS_NODISCARD qps_status_t init();
  void terminate();

  JSContext& ctx() { return *ctx_; }
  void dump_error(FILE* out) const;

  QPS_NODISCARD qps_status_t register_image(const char* id, const char* path);
  QPS_NODISCARD qps_status_t create_canvas(int width, int height,
                                           JsValGuard& out_canvas);
  QPS_NODISCARD qps_status_t define_scope(const ScopeConfig& config,
                                          JsValGuard& out_canvas);
  QPS_NODISCARD qps_status_t setup(JsValGuard& canvas, JsValGuard& out_scope);
  QPS_NODISCARD qps_status_t compile(const char* source, JsValGuard& out_code);
  QPS_NODISCARD qps_status_t execute(const JsValGuard& scope,
                                     const JsValGuard& code);
  QPS_NODISCARD qps_status_t export_svg(const JsValGuard& scope,
                                        OwnedBuf<char>& out_svg);
};

}  // namespace qps

#endif  // QUICKPS_QUICKPS_HPP_
