#ifndef QUICKPS_CANVAS_RENDER_BACKEND_H_
#define QUICKPS_CANVAS_RENDER_BACKEND_H_

#include <stddef.h>
#include <stdint.h>

#include "libquickps/canvas/status.h"

namespace qps {

/* Opaque handle to the production Context (never dereferenced in
 * verified code). */
struct RenderCtxHandle;

struct SurfaceView {
  uint8_t* QPS_NULLABLE pixels;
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
  uint8_t* QPS_NULLABLE data;
  size_t data_len;
};

/* Narrow rendering backend operations (zero <blend2d.h> in verified TUs). */
class DashArray;

class RenderBackend {
 public:
  static void* QPS_NULLABLE DashCreate();
  static void DashDestroy(void* QPS_NULLABLE impl);
  static void DashReserve(void* QPS_NULLABLE impl, size_t n);
  static void DashAppend(void* QPS_NULLABLE impl,
                         const double* QPS_NULLABLE items, size_t n);
  static void DashAssign(void* QPS_NULLABLE impl,
                         const double* QPS_NULLABLE items, size_t n);
  static size_t DashSize(const void* QPS_NULLABLE impl);
  static const double* QPS_NULLABLE DashData(const void* QPS_NULLABLE impl);

  static void* QPS_NULLABLE SurfaceCreateHandle();
  static void SurfaceDestroyHandle(void* QPS_NULLABLE impl);
  static bool SurfaceAlloc(void* QPS_NULLABLE impl, int w, int h);
  static void SurfaceReset(void* QPS_NULLABLE impl);
  static void SurfaceClearAll(void* QPS_NULLABLE impl);
  static bool SurfaceReadFromFile(void* QPS_NULLABLE impl,
                                  const char* QPS_NULLABLE path);
  static bool SurfaceReadFromData(void* QPS_NULLABLE impl,
                                  const uint8_t* QPS_NULLABLE data, size_t len);
  static bool SurfaceGetSize(const void* QPS_NULLABLE impl, int& out_w,
                             int& out_h);

  static bool LockSurfaceRead(RenderCtxHandle& ctx, SurfaceView& out);
  static bool LockSurfaceWrite(RenderCtxHandle& ctx, SurfaceView& out);
  static void SetStrokeDash(RenderCtxHandle& ctx, const DashArray& dash);
  static void GetStrokeDash(const RenderCtxHandle& ctx, DashArray& out_dash);
};

// RAII wrapper for a Blend2D float64 dash array (prod: BLArrayCore,
// stub: 1-byte malloc sentinel + bounded fake data).
class DashArray {
  void* QPS_NULLABLE impl_;

 public:
  DashArray() : impl_(RenderBackend::DashCreate()) {}
  ~DashArray() { RenderBackend::DashDestroy(impl_); }
  DashArray(const DashArray&) = delete;
  DashArray& operator=(const DashArray&) = delete;

  void Reserve(size_t n) { RenderBackend::DashReserve(impl_, n); }
  void Append(const double* QPS_NULLABLE items, size_t n) {
    RenderBackend::DashAppend(impl_, items, n);
  }
  void Assign(const double* QPS_NULLABLE items, size_t n) {
    RenderBackend::DashAssign(impl_, items, n);
  }
  size_t size() const { return RenderBackend::DashSize(impl_); }
  const double* QPS_NULLABLE data() const {
    return RenderBackend::DashData(impl_);
  }

  void* QPS_NULLABLE raw_impl() { return impl_; }
  const void* QPS_NULLABLE raw_impl() const { return impl_; }
};

// RAII wrapper for a Blend2D offscreen surface (prod: BLImageCore,
// stub: 1-byte malloc sentinel with nondet OOM on create).
class RenderSurface {
  void* QPS_NULLABLE impl_;
  int width_;
  int height_;

 public:
  RenderSurface()
      : impl_(RenderBackend::SurfaceCreateHandle()), width_(0), height_(0) {}
  ~RenderSurface() { RenderBackend::SurfaceDestroyHandle(impl_); }
  RenderSurface(const RenderSurface&) = delete;
  RenderSurface& operator=(const RenderSurface&) = delete;

  QPS_NODISCARD qps::Status Create(int w, int h) {
    if (w <= 0 || h <= 0) {
      return qps::kCanvasErrInvalidDim;
    }
    if (impl_ == nullptr || !RenderBackend::SurfaceAlloc(impl_, w, h)) {
      return qps::kCanvasErrSurfaceAlloc;
    }
    width_ = w;
    height_ = h;
    return qps::kOk;
  }
  void Reset() {
    RenderBackend::SurfaceReset(impl_);
    width_ = 0;
    height_ = 0;
  }
  void ClearAll() {
    if (!is_empty()) {
      RenderBackend::SurfaceClearAll(impl_);
    }
  }
  int width() const { return width_; }
  int height() const { return height_; }
  bool is_empty() const { return width_ <= 0 || height_ <= 0; }
};

}  // namespace qps

#endif  // QUICKPS_CANVAS_RENDER_BACKEND_H_
