#include <stdlib.h>

#include <libquickps/canvas/context_ops.hpp>

extern "C" {
int nondet_int(void);
double nondet_double(void);
}

static void verify_assume(bool cond) {
#ifdef __CPROVER__
  __CPROVER_assume(cond);
#else
  (void)cond;
#endif
}

#ifdef __CPROVER__
#define VERIFY_ASSERT(cond, msg) __CPROVER_assert((cond), (msg))
#else
#define VERIFY_ASSERT(cond, msg) ((void)(cond))
#endif

namespace qps {
struct RenderCtxHandle {
  int dummy;
};
}  // namespace qps

static void verify_surface_lifecycle() {
  int w = nondet_int();
  int h = nondet_int();
  verify_assume(w >= -1 && w <= 4);
  verify_assume(h >= -1 && h <= 4);

  qps::RenderSurface surf;
  qps_status_t err = qps::surface_init_and_resize(surf, w, h, 2, 0);
  VERIFY_ASSERT(err == QPS_OK || err == QPS_CANVAS_ERR_INVALID_DIM ||
                    err == QPS_CANVAS_ERR_SURFACE_ALLOC,
                "surface_init_and_resize returns known status");
}

static void verify_get_image_data() {
  qps::RenderCtxHandle ctx;
  ctx.dummy = 0;
  int sx = nondet_int();
  int sy = nondet_int();
  qps::OwnedBuf<uint8_t> pixels;
  size_t len = 0;
  qps_status_t err =
      qps::context_get_image_data(ctx, sx, sy, 1, 1, pixels, len);
  if (err == QPS_OK) {
    VERIFY_ASSERT(pixels.ok() && len == 4u, "QPS_OK yields valid 4-byte buf");
  } else {
    VERIFY_ASSERT(err == QPS_ERR_OOM && !pixels.ok() && len == 0u,
                  "OOM leaves out_pixels empty");
  }

  qps_status_t bad =
      qps::context_get_image_data(ctx, sx, sy, 0, 1, pixels, len);
  VERIFY_ASSERT(bad == QPS_CANVAS_ERR_INVALID_DIM && !pixels.ok() && len == 0u,
                "zero width returns QPS_CANVAS_ERR_INVALID_DIM");
}

static void verify_put_image_data() {
  qps::RenderCtxHandle ctx;
  ctx.dummy = 0;
  uint8_t pixels[4] = {10, 20, 30, 128};
  qps::PixelData img;
  img.width = 1;
  img.height = 1;
  img.data = pixels;
  img.data_len = sizeof(pixels);

  int dx = nondet_int();
  int dy = nondet_int();
  qps::RectI dirty;
  dirty.x = nondet_int();
  dirty.y = nondet_int();
  dirty.w = nondet_int();
  dirty.h = nondet_int();
  qps::context_put_image_data(ctx, img, dx, dy, dirty);
}

static void verify_line_dash() {
  qps::RenderCtxHandle ctx;
  ctx.dummy = 0;
  double segs[2] = {3.0, 5.0};
  qps::context_set_line_dash(ctx, segs, 2u);

  qps::OwnedBuf<double> dash_out;
  size_t dash_cnt = 0;
  qps_status_t err = qps::context_get_line_dash(ctx, dash_out, dash_cnt);
  if (err != QPS_OK) {
    VERIFY_ASSERT(err == QPS_ERR_OOM && !dash_out.ok() && dash_cnt == 0u,
                  "dash OOM leaves out_segs empty");
  }
}

int main() {
  int mode = nondet_int();
  if (mode == 0) {
    verify_surface_lifecycle();
  } else if (mode == 1) {
    verify_get_image_data();
  } else if (mode == 2) {
    verify_put_image_data();
  } else {
    verify_line_dash();
  }
  return 0;
}
