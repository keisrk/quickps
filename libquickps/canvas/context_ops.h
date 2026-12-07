#ifndef QUICKPS_CANVAS_CONTEXT_OPS_H_
#define QUICKPS_CANVAS_CONTEXT_OPS_H_

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "libquickps/canvas/render_backend.h"

namespace qps {

class PixelBuf {
  uint8_t* QPS_NULLABLE data_;
  size_t len_;

 public:
  PixelBuf() : data_(nullptr), len_(0) {}
  PixelBuf(uint8_t* QPS_NULLABLE p, size_t len) : data_(p), len_(len) {}
  ~PixelBuf() { free(data_); }
  PixelBuf(const PixelBuf&) = delete;
  PixelBuf& operator=(const PixelBuf&) = delete;

  uint8_t* QPS_NULLABLE data() const { return data_; }
  size_t size() const { return len_; }
  bool ok() const { return data_ != nullptr; }
  uint8_t& operator[](size_t i) const { return data_[i]; }

  void reset(uint8_t* QPS_NULLABLE p = nullptr, size_t len = 0) {
    if (data_ != p) {
      free(data_);
      data_ = p;
    }
    len_ = p != nullptr ? len : 0;
  }

  void swap(PixelBuf& other) {
    uint8_t* tmp_p = data_;
    data_ = other.data_;
    other.data_ = tmp_p;
    size_t tmp_l = len_;
    len_ = other.len_;
    other.len_ = tmp_l;
  }
};

class LineDashBuf {
  double* QPS_NULLABLE data_;
  size_t count_;

 public:
  LineDashBuf() : data_(nullptr), count_(0) {}
  LineDashBuf(double* QPS_NULLABLE p, size_t count) : data_(p), count_(count) {}
  ~LineDashBuf() { free(data_); }
  LineDashBuf(const LineDashBuf&) = delete;
  LineDashBuf& operator=(const LineDashBuf&) = delete;

  double* QPS_NULLABLE data() const { return data_; }
  size_t size() const { return count_; }
  bool ok() const { return data_ != nullptr; }
  double& operator[](size_t i) const { return data_[i]; }

  double* QPS_NULLABLE release() {
    double* out = data_;
    data_ = nullptr;
    count_ = 0;
    return out;
  }

  void reset(double* QPS_NULLABLE p = nullptr, size_t count = 0) {
    if (data_ != p) {
      free(data_);
      data_ = p;
    }
    count_ = p != nullptr ? count : 0;
  }

  void swap(LineDashBuf& other) {
    double* tmp_p = data_;
    data_ = other.data_;
    other.data_ = tmp_p;
    size_t tmp_c = count_;
    count_ = other.count_;
    other.count_ = tmp_c;
  }
};

QPS_NODISCARD qps::Status ContextGetImageData(RenderCtxHandle& ctx, int sx,
                                              int sy, int sw, int sh,
                                              PixelBuf& out_pixels);
void ContextPutImageData(RenderCtxHandle& ctx, const PixelData& data, int dx,
                         int dy, const RectI& dirty_rect);
void ContextSetLineDash(RenderCtxHandle& ctx,
                        const double* QPS_NULLABLE segments, size_t count);
QPS_NODISCARD qps::Status ContextGetLineDash(const RenderCtxHandle& ctx,
                                             LineDashBuf& out_segs);

/* RAII canvas surface lifecycle (creation + resize + teardown under OOM). */
QPS_NODISCARD qps::Status SurfaceInitAndResize(RenderSurface& surf, int init_w,
                                               int init_h, int next_w,
                                               int next_h);

}  // namespace qps

#endif  // QUICKPS_CANVAS_CONTEXT_OPS_H_
