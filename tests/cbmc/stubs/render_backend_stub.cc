#include <stdlib.h>

#include "libquickps/canvas/render_backend.h"

extern "C" {
int nondet_int(void);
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

void* RenderBackend::DashCreate() { return malloc(1u); }

void RenderBackend::DashDestroy(void* impl) { free(impl); }

void RenderBackend::DashReserve(void* impl, size_t n) {
  (void)impl;
  (void)n;
}

void RenderBackend::DashAppend(void* impl, const double* items, size_t n) {
  (void)impl;
  (void)items;
  (void)n;
}

void RenderBackend::DashAssign(void* impl, const double* items, size_t n) {
  (void)impl;
  (void)items;
  (void)n;
}

size_t RenderBackend::DashSize(const void* impl) {
  (void)impl;
  uint32_t n = nondet_uint32();
  verify_assume(n <= 2u);
  return n;
}

const double* RenderBackend::DashData(const void* impl) {
  (void)impl;
  return g_fake_dash;
}

/* --- RenderSurface backend (1-byte sentinel leak tracking + nondet OOM) --- */

void* RenderBackend::SurfaceCreateHandle() { return malloc(1u); }

void RenderBackend::SurfaceDestroyHandle(void* impl) { free(impl); }

bool RenderBackend::SurfaceAlloc(void* impl, int w, int h) {
  if (impl == nullptr || w <= 0 || h <= 0) {
    return false;
  }
  return !nondet_bool(); /* nondet OOM */
}

void RenderBackend::SurfaceReset(void* impl) { (void)impl; }

void RenderBackend::SurfaceClearAll(void* impl) { (void)impl; }

bool RenderBackend::SurfaceReadFromFile(void* impl, const char* path) {
  if (impl == nullptr || path == nullptr) {
    return false;
  }
  return !nondet_bool();
}

bool RenderBackend::SurfaceReadFromData(void* impl, const uint8_t* data,
                                        size_t len) {
  if (impl == nullptr || data == nullptr || len == 0) {
    return false;
  }
  (void)data[0];
  (void)data[len - 1u];
  return !nondet_bool();
}

bool RenderBackend::SurfaceGetSize(const void* impl, int& out_w, int& out_h) {
  if (impl == nullptr || nondet_bool()) {
    out_w = 0;
    out_h = 0;
    return false;
  }
  int w = nondet_int();
  int h = nondet_int();
  verify_assume(w >= 0 && w <= kMaxCanvasDim);
  verify_assume(h >= 0 && h <= kMaxCanvasDim);
  out_w = w;
  out_h = h;
  return true;
}

/* --- RenderBackend (bounded 2x2 surface view) --- */

bool RenderBackend::LockSurfaceRead(RenderCtxHandle& ctx, SurfaceView& out) {
  (void)ctx;
  out.pixels = g_fake_surface;
  out.width = 2;
  out.height = 2;
  out.stride = 2 * 4;
  return true;
}

bool RenderBackend::LockSurfaceWrite(RenderCtxHandle& ctx, SurfaceView& out) {
  return LockSurfaceRead(ctx, out);
}

void RenderBackend::SetStrokeDash(RenderCtxHandle& ctx, const DashArray& dash) {
  (void)ctx;
  (void)dash;
}

void RenderBackend::GetStrokeDash(const RenderCtxHandle& ctx,
                                  DashArray& out_dash) {
  (void)ctx;
  (void)out_dash;
}

}  // namespace qps
