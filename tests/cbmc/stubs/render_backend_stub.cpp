#include <stdlib.h>

#include <libquickps/canvas/render_backend.hpp>

extern "C" {
uint32_t nondet_uint32(void);
bool nondet_bool(void);
}

namespace qps {

static void verify_assume(bool cond) {
#ifdef __CPROVER__
  __CPROVER_assume(cond);
#else
  (void)cond;
#endif
}

static uint8_t g_fake_surface[2 * 2 * 4];
static double g_fake_dash[2] = {3.0, 5.0};

/* --- DashArray backend (1-byte sentinel leak tracking) --- */

void* RenderBackend::dash_create() { return malloc(1u); }

void RenderBackend::dash_destroy(void* impl) { free(impl); }

void RenderBackend::dash_reserve(void* impl, size_t n) {
  (void)impl;
  (void)n;
}

void RenderBackend::dash_append(void* impl, const double* items, size_t n) {
  (void)impl;
  (void)items;
  (void)n;
}

void RenderBackend::dash_assign(void* impl, const double* items, size_t n) {
  (void)impl;
  (void)items;
  (void)n;
}

size_t RenderBackend::dash_size(const void* impl) {
  (void)impl;
  uint32_t n = nondet_uint32();
  verify_assume(n <= 2u);
  return n;
}

const double* RenderBackend::dash_data(const void* impl) {
  (void)impl;
  return g_fake_dash;
}

/* --- RenderSurface backend (1-byte sentinel leak tracking + nondet OOM) --- */

void* RenderBackend::surface_create_handle() { return malloc(1u); }

void RenderBackend::surface_destroy_handle(void* impl) { free(impl); }

bool RenderBackend::surface_alloc(void* impl, int w, int h) {
  if (impl == nullptr || w <= 0 || h <= 0) {
    return false;
  }
  return !nondet_bool(); /* nondet OOM */
}

void RenderBackend::surface_reset(void* impl) { (void)impl; }

void RenderBackend::surface_clear_all(void* impl) { (void)impl; }

/* --- RenderBackend (bounded 2x2 surface view) --- */

bool RenderBackend::lock_surface_read(RenderCtxHandle* ctx, SurfaceView* out) {
  (void)ctx;
  out->pixels = g_fake_surface;
  out->width = 2;
  out->height = 2;
  out->stride = 2 * 4;
  return true;
}

bool RenderBackend::lock_surface_write(RenderCtxHandle* ctx, SurfaceView* out) {
  return lock_surface_read(ctx, out);
}

void RenderBackend::set_stroke_dash(RenderCtxHandle* ctx,
                                    const DashArray& dash) {
  (void)ctx;
  (void)dash;
}

void RenderBackend::get_stroke_dash(const RenderCtxHandle* ctx,
                                    DashArray* dash_out) {
  (void)ctx;
  (void)dash_out;
}

}  // namespace qps
