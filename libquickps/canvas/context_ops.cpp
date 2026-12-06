#include <stdlib.h>

#include <libquickps/canvas/context_ops.hpp>

namespace qps {

qps_status_t context_get_image_data(RenderCtxHandle& ctx, int sx, int sy,
                                    int sw, int sh,
                                    OwnedBuf<uint8_t>& out_pixels,
                                    size_t& out_len) {
  out_pixels.reset();
  out_len = 0;

  if (sw <= 0 || sh <= 0) {
    return QPS_CANVAS_ERR_INVALID_DIM;
  }
  size_t total = static_cast<size_t>(sw) * static_cast<size_t>(sh) * 4u;
  OwnedBuf<uint8_t> buf(static_cast<uint8_t*>(calloc(total, 1u)));
  if (!buf.ok()) {
    return QPS_ERR_OOM;
  }

  SurfaceView view;
  if (!RenderBackend::lock_surface_read(ctx, view) || view.pixels == nullptr) {
    out_pixels.swap(buf);
    out_len = total;
    return QPS_OK;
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
  return QPS_OK;
}

void context_put_image_data(RenderCtxHandle& ctx, const PixelData& data, int dx,
                            int dy, const RectI& dirty_rect) {
  if (data.data == nullptr || data.width <= 0 || data.height <= 0) {
    return;
  }

  SurfaceView view;
  if (!RenderBackend::lock_surface_write(ctx, view) || view.pixels == nullptr) {
    return;
  }

  int start_x = dirty_rect.x > 0 ? dirty_rect.x : 0;
  int start_y = dirty_rect.y > 0 ? dirty_rect.y : 0;
  int64_t raw_end_x =
      static_cast<int64_t>(dirty_rect.x) + static_cast<int64_t>(dirty_rect.w);
  int64_t raw_end_y =
      static_cast<int64_t>(dirty_rect.y) + static_cast<int64_t>(dirty_rect.h);
  int end_x = raw_end_x > data.width
                  ? data.width
                  : (raw_end_x < 0 ? 0 : static_cast<int>(raw_end_x));
  int end_y = raw_end_y > data.height
                  ? data.height
                  : (raw_end_y < 0 ? 0 : static_cast<int>(raw_end_y));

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

void context_set_line_dash(RenderCtxHandle& ctx, const double* segments,
                           size_t count) {
  for (size_t i = 0; i < count; i++) {
    double v = segments[i];
    if (!(v >= 0.0) || (v - v) != 0.0) {
      return;
    }
  }
  DashArray dash;
  if (count % 2u == 1u) {
    dash.reserve(count * 2u);
    dash.append(segments, count);
    dash.append(segments, count);
  } else if (count > 0) {
    dash.assign(segments, count);
  }
  RenderBackend::set_stroke_dash(ctx, dash);
}

qps_status_t context_get_line_dash(const RenderCtxHandle& ctx,
                                   OwnedBuf<double>& out_segs,
                                   size_t& out_count) {
  out_segs.reset();
  out_count = 0;
  DashArray dash;
  RenderBackend::get_stroke_dash(ctx, dash);
  size_t n = dash.size();
  if (n == 0) {
    return QPS_OK;
  }
  OwnedBuf<double> tmp(static_cast<double*>(malloc(n * sizeof(double))));
  if (!tmp.ok()) {
    return QPS_ERR_OOM;
  }
  const double* src = dash.data();
  for (size_t i = 0; i < n; i++) {
    tmp[i] = src[i];
  }
  out_segs.swap(tmp);
  out_count = n;
  return QPS_OK;
}

qps_status_t surface_init_and_resize(RenderSurface& surf, int init_w,
                                     int init_h, int next_w, int next_h) {
  if (init_w > kMaxCanvasDim || init_h > kMaxCanvasDim ||
      next_w > kMaxCanvasDim || next_h > kMaxCanvasDim) {
    return QPS_CANVAS_ERR_INVALID_DIM;
  }
  if (init_w > 0 && init_h > 0) {
    qps_status_t err = surf.create(init_w, init_h);
    if (err != QPS_OK) {
      return err;
    }
    surf.clear_all();
  }
  if (next_w > 0 && next_h > 0) {
    qps_status_t err = surf.create(next_w, next_h);
    if (err != QPS_OK) {
      surf.reset();
      return err;
    }
    surf.clear_all();
  } else {
    surf.reset();
  }
  return QPS_OK;
}

}  // namespace qps
