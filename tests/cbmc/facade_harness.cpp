#include <stdint.h>

#include <libquickps/canvas/facade_ops.hpp>

extern "C" int nondet_int(void);

namespace qps {
struct JsCtx {
  int dummy;
};
struct Context2dHandle {
  int dummy;
};
struct CanvasHandle {
  int dummy;
};
}  // namespace qps

int main() {
  qps::JsCtx ctx;
  ctx.dummy = 0;
  qps::Context2dHandle c2d;
  c2d.dummy = 0;
  qps::CanvasHandle cvs;
  cvs.dummy = 0;

  qps::JsVal argv[4];
  for (int i = 0; i < 4; i++) {
    argv[i] = qps::JsBackend::undef();
  }

  int argc = nondet_int();
#ifdef __CPROVER__
  __CPROVER_assume(argc >= 0 && argc <= 4);
#else
  if (argc < 0 || argc > 4) argc = 2;
#endif

  (void)qps::facade_c2d_create_image_data(ctx, argc, argv);
  (void)qps::facade_c2d_set_line_dash(ctx, c2d, argc, argv);
  (void)qps::facade_c2d_get_line_dash(ctx, c2d, argc);
  (void)qps::facade_canvas_to_data_url(ctx, cvs, argc, argv);
  (void)qps::facade_canvas_write(ctx, cvs, argc, argv);

  return 0;
}
