#ifndef QUICKPS_CANVAS_RENDER_BACKEND_HPP_
#define QUICKPS_CANVAS_RENDER_BACKEND_HPP_

#include <libquickps/canvas/status.h>
#include <stddef.h>
#include <stdint.h>

namespace qps {

/* Opaque handle to the production qps_context_t (never dereferenced in
 * verified code). */
struct RenderCtxHandle;

struct SurfaceView {
  uint8_t* pixels;
  int width;
  int height;
  ptrdiff_t stride;
};

struct RectI {
  int x;
  int y;
  int w;
  int h;
};

struct PixelData {
  int width;
  int height;
  uint8_t* data;
  size_t data_len;
};

/* Narrow rendering backend operations (zero <blend2d.h> in verified TUs). */
class DashArray;

class RenderBackend {
 public:
  static void* dash_create();
  static void dash_destroy(void* impl);
  static void dash_reserve(void* impl, size_t n);
  static void dash_append(void* impl, const double* items, size_t n);
  static void dash_assign(void* impl, const double* items, size_t n);
  static size_t dash_size(const void* impl);
  static const double* dash_data(const void* impl);

  static void* surface_create_handle();
  static void surface_destroy_handle(void* impl);
  static bool surface_alloc(void* impl, int w, int h);
  static void surface_reset(void* impl);
  static void surface_clear_all(void* impl);

  static bool lock_surface_read(RenderCtxHandle& ctx, SurfaceView& out);
  static bool lock_surface_write(RenderCtxHandle& ctx, SurfaceView& out);
  static void set_stroke_dash(RenderCtxHandle& ctx, const DashArray& dash);
  static void get_stroke_dash(const RenderCtxHandle& ctx, DashArray& out_dash);
};

/* RAII wrapper for a Blend2D float64 dash array (prod: BLArrayCore,
 * stub: 1-byte malloc sentinel + bounded fake data). */
class DashArray {
  void* impl_;

 public:
  DashArray() : impl_(RenderBackend::dash_create()) {}
  ~DashArray() { RenderBackend::dash_destroy(impl_); }
  DashArray(const DashArray&) = delete;
  DashArray& operator=(const DashArray&) = delete;

  void reserve(size_t n) { RenderBackend::dash_reserve(impl_, n); }
  void append(const double* items, size_t n) {
    RenderBackend::dash_append(impl_, items, n);
  }
  void assign(const double* items, size_t n) {
    RenderBackend::dash_assign(impl_, items, n);
  }
  size_t size() const { return RenderBackend::dash_size(impl_); }
  const double* data() const { return RenderBackend::dash_data(impl_); }

  void* raw_impl() { return impl_; }
  const void* raw_impl() const { return impl_; }
};

/* RAII wrapper for a Blend2D offscreen surface (prod: BLImageCore,
 * stub: 1-byte malloc sentinel with nondet OOM on create). */
class RenderSurface {
  void* impl_;
  int width_;
  int height_;

 public:
  RenderSurface()
      : impl_(RenderBackend::surface_create_handle()), width_(0), height_(0) {}
  ~RenderSurface() { RenderBackend::surface_destroy_handle(impl_); }
  RenderSurface(const RenderSurface&) = delete;
  RenderSurface& operator=(const RenderSurface&) = delete;

  QPS_NODISCARD qps_status_t create(int w, int h) {
    if (w <= 0 || h <= 0) {
      return QPS_CANVAS_ERR_INVALID_DIM;
    }
    if (impl_ == nullptr || !RenderBackend::surface_alloc(impl_, w, h)) {
      return QPS_CANVAS_ERR_SURFACE_ALLOC;
    }
    width_ = w;
    height_ = h;
    return QPS_OK;
  }
  void reset() {
    RenderBackend::surface_reset(impl_);
    width_ = 0;
    height_ = 0;
  }
  void clear_all() {
    if (!is_empty()) {
      RenderBackend::surface_clear_all(impl_);
    }
  }
  int width() const { return width_; }
  int height() const { return height_; }
  bool is_empty() const { return width_ <= 0 || height_ <= 0; }
};

}  // namespace qps

#endif  // QUICKPS_CANVAS_RENDER_BACKEND_HPP_
