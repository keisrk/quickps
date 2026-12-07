#include "libquickps/canvas/context_ops.h"

#include <stdlib.h>

namespace qps {

namespace context_ops_detail {

int ClampToRange(int64_t v, int max_val) {
  if (v > max_val) {
    return max_val;
  }
  if (v < 0) {
    return 0;
  }
  return static_cast<int>(v);
}

}  // namespace context_ops_detail

qps::Status ContextGetImageData(RenderCtxHandle& ctx, int sx, int sy, int sw,
                                int sh, UniquePtr<uint8_t>& out_pixels,
                                size_t& out_len) {
  out_pixels.reset();
  out_len = 0;

  if (sw <= 0 || sh <= 0) {
    return qps::kCanvasErrInvalidDim;
  }
  size_t total = static_cast<size_t>(sw) * static_cast<size_t>(sh) * 4u;
  UniquePtr<uint8_t> buf(static_cast<uint8_t*>(calloc(total, 1u)));
  if (!buf.ok()) {
    return qps::kErrOom;
  }

  SurfaceView view;
  if (!RenderBackend::LockSurfaceRead(ctx, view) || view.pixels == nullptr) {
    out_pixels.swap(buf);
    out_len = total;
    return qps::kOk;
  }

  for (int y = 0; y < sh; y++) {
    int64_t src_y = static_cast<int64_t>(sy) + static_cast<int64_t>(y);
    for (int x = 0; x < sw; x++) {
      int64_t src_x = static_cast<int64_t>(sx) + static_cast<int64_t>(x);
      size_t dst_idx = (static_cast<size_t>(y) * static_cast<size_t>(sw) +
                        static_cast<size_t>(x)) *
                       4u;
      if (src_x < 0 || src_x >= view.width || src_y < 0 ||
          src_y >= view.height) {
        continue;
      }

      const uint8_t* px = view.pixels +
                          static_cast<ptrdiff_t>(src_y) * view.stride +
                          static_cast<size_t>(src_x) * 4u;
      /* BL_FORMAT_PRGB32 on little-endian: B, G, R, A */
      uint8_t b = px[0];
      uint8_t g = px[1];
      uint8_t r = px[2];
      uint8_t a = px[3];

      if (a == 0) {
        /* already zeroed */
      } else if (a == 255) {
        buf[dst_idx + 0] = r;
        buf[dst_idx + 1] = g;
        buf[dst_idx + 2] = b;
        buf[dst_idx + 3] = 255;
      } else {
        buf[dst_idx + 0] = static_cast<uint8_t>((r * 255u + a / 2u) / a);
        buf[dst_idx + 1] = static_cast<uint8_t>((g * 255u + a / 2u) / a);
        buf[dst_idx + 2] = static_cast<uint8_t>((b * 255u + a / 2u) / a);
        buf[dst_idx + 3] = a;
      }
    }
  }
  out_pixels.swap(buf);
  out_len = total;
  return qps::kOk;
}

void ContextPutImageData(RenderCtxHandle& ctx, const PixelData& data, int dx,
                         int dy, const RectI& dirty_rect) {
  if (data.data == nullptr || data.width <= 0 || data.height <= 0) {
    return;
  }

  SurfaceView view;
  if (!RenderBackend::LockSurfaceWrite(ctx, view) || view.pixels == nullptr) {
    return;
  }

  int start_x = dirty_rect.x > 0 ? dirty_rect.x : 0;
  int start_y = dirty_rect.y > 0 ? dirty_rect.y : 0;
  int64_t raw_end_x =
      static_cast<int64_t>(dirty_rect.x) + static_cast<int64_t>(dirty_rect.w);
  int64_t raw_end_y =
      static_cast<int64_t>(dirty_rect.y) + static_cast<int64_t>(dirty_rect.h);
  int end_x = context_ops_detail::ClampToRange(raw_end_x, data.width);
  int end_y = context_ops_detail::ClampToRange(raw_end_y, data.height);

  for (int y = start_y; y < end_y; y++) {
    int64_t target_y = static_cast<int64_t>(dy) + static_cast<int64_t>(y);
    if (target_y < 0 || target_y >= view.height) {
      continue;
    }
    uint8_t* row = view.pixels + static_cast<ptrdiff_t>(target_y) * view.stride;
    for (int x = start_x; x < end_x; x++) {
      int64_t target_x = static_cast<int64_t>(dx) + static_cast<int64_t>(x);
      if (target_x < 0 || target_x >= view.width) {
        continue;
      }
      size_t src_idx =
          (static_cast<size_t>(y) * static_cast<size_t>(data.width) +
           static_cast<size_t>(x)) *
          4u;
      if (src_idx + 3u >= data.data_len) {
        continue;
      }

      uint8_t r = data.data[src_idx + 0];
      uint8_t g = data.data[src_idx + 1];
      uint8_t b = data.data[src_idx + 2];
      uint8_t a = data.data[src_idx + 3];

      uint8_t* dst = row + static_cast<size_t>(target_x) * 4u;
      if (a == 0) {
        dst[0] = 0;
        dst[1] = 0;
        dst[2] = 0;
        dst[3] = 0;
      } else if (a == 255) {
        dst[0] = b;
        dst[1] = g;
        dst[2] = r;
        dst[3] = 255;
      } else {
        dst[0] =
            static_cast<uint8_t>((static_cast<uint32_t>(b) * a + 127u) / 255u);
        dst[1] =
            static_cast<uint8_t>((static_cast<uint32_t>(g) * a + 127u) / 255u);
        dst[2] =
            static_cast<uint8_t>((static_cast<uint32_t>(r) * a + 127u) / 255u);
        dst[3] = a;
      }
    }
  }
}

void ContextSetLineDash(RenderCtxHandle& ctx, const double* segments,
                        size_t count) {
  if (segments == nullptr) {
    count = 0;
  }
  for (size_t i = 0; i < count; i++) {
    double v = segments[i];
    // IEEE-754 finite check without <math.h> (CBMC C++11 compatibility).
    if (!(v >= 0.0) || (v - v) != 0.0) {  // NOLINT(misc-redundant-expression)
      return;
    }
  }
  DashArray dash;
  if (count % 2u == 1u) {
    dash.Reserve(count * 2u);
    dash.Append(segments, count);
    dash.Append(segments, count);
  } else if (count > 0) {
    dash.Assign(segments, count);
  }
  RenderBackend::SetStrokeDash(ctx, dash);
}

qps::Status ContextGetLineDash(const RenderCtxHandle& ctx,
                               UniquePtr<double>& out_segs, size_t& out_count) {
  out_segs.reset();
  out_count = 0;
  DashArray dash;
  RenderBackend::GetStrokeDash(ctx, dash);
  size_t n = dash.size();
  if (n == 0) {
    return qps::kOk;
  }
  UniquePtr<double> tmp(static_cast<double*>(malloc(n * sizeof(double))));
  if (!tmp.ok()) {
    return qps::kErrOom;
  }
  const double* src = dash.data();
  for (size_t i = 0; i < n; i++) {
    tmp[i] = src[i];
  }
  out_segs.swap(tmp);
  out_count = n;
  return qps::kOk;
}

qps::Status SurfaceInitAndResize(RenderSurface& surf, int init_w, int init_h,
                                 int next_w, int next_h) {
  if (init_w > kMaxCanvasDim || init_h > kMaxCanvasDim ||
      next_w > kMaxCanvasDim || next_h > kMaxCanvasDim) {
    return qps::kCanvasErrInvalidDim;
  }
  if (init_w > 0 && init_h > 0) {
    qps::Status err = surf.Create(init_w, init_h);
    if (err != qps::kOk) {
      return err;
    }
    surf.ClearAll();
  }
  if (next_w > 0 && next_h > 0) {
    qps::Status err = surf.Create(next_w, next_h);
    if (err != qps::kOk) {
      surf.Reset();
      return err;
    }
    surf.ClearAll();
  } else {
    surf.Reset();
  }
  return qps::kOk;
}

}  // namespace qps
