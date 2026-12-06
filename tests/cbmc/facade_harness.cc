#include <stdint.h>

#include "libquickps/canvas/facade_ops.h"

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
    argv[i] = qps::JsBackend::Undef();
  }

  int argc = nondet_int();
#ifdef __CPROVER__
  __CPROVER_assume(argc >= 0 && argc <= 4);
#else
  if (argc < 0 || argc > 4) argc = 2;
#endif

  (void)qps::FacadeC2dCreateImageData(ctx, argc, argv);
  (void)qps::FacadeC2dSetLineDash(ctx, c2d, argc, argv);
  (void)qps::FacadeC2dGetLineDash(ctx, c2d, argc);
  (void)qps::FacadeCanvasToDataUrl(ctx, cvs, argc, argv);
  (void)qps::FacadeCanvasWrite(ctx, cvs, argc, argv);

  return 0;
}
