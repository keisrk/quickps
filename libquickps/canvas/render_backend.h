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
  static void* DashCreate();
  static void DashDestroy(void* impl);
  static void DashReserve(void* impl, size_t n);
  static void DashAppend(void* impl, const double* items, size_t n);
  static void DashAssign(void* impl, const double* items, size_t n);
  static size_t DashSize(const void* impl);
  static const double* DashData(const void* impl);

  static void* SurfaceCreateHandle();
  static void SurfaceDestroyHandle(void* impl);
  static bool SurfaceAlloc(void* impl, int w, int h);
  static void SurfaceReset(void* impl);
  static void SurfaceClearAll(void* impl);
  static bool SurfaceReadFromFile(void* impl, const char* path);
  static bool SurfaceReadFromData(void* impl, const uint8_t* data, size_t len);
  static bool SurfaceGetSize(const void* impl, int& out_w, int& out_h);

  static bool LockSurfaceRead(RenderCtxHandle& ctx, SurfaceView& out);
  static bool LockSurfaceWrite(RenderCtxHandle& ctx, SurfaceView& out);
  static void SetStrokeDash(RenderCtxHandle& ctx, const DashArray& dash);
  static void GetStrokeDash(const RenderCtxHandle& ctx, DashArray& out_dash);
};

// RAII wrapper for a Blend2D float64 dash array (prod: BLArrayCore,
// stub: 1-byte malloc sentinel + bounded fake data).
class DashArray {
  void* impl_;

 public:
  DashArray() : impl_(RenderBackend::DashCreate()) {}
  ~DashArray() { RenderBackend::DashDestroy(impl_); }
  DashArray(const DashArray&) = delete;
  DashArray& operator=(const DashArray&) = delete;

  void Reserve(size_t n) { RenderBackend::DashReserve(impl_, n); }
  void Append(const double* items, size_t n) {
    RenderBackend::DashAppend(impl_, items, n);
  }
  void Assign(const double* items, size_t n) {
    RenderBackend::DashAssign(impl_, items, n);
  }
  size_t size() const { return RenderBackend::DashSize(impl_); }
  const double* data() const { return RenderBackend::DashData(impl_); }

  void* raw_impl() { return impl_; }
  const void* raw_impl() const { return impl_; }
};

// RAII wrapper for a Blend2D offscreen surface (prod: BLImageCore,
// stub: 1-byte malloc sentinel with nondet OOM on create).
class RenderSurface {
  void* impl_;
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
