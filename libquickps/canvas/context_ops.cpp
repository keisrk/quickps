#include <libquickps/canvas/context_ops.hpp>

#include <stdlib.h>

namespace qps {

PixelData context_get_image_data(RenderCtxHandle* ctx, int sx, int sy, int sw,
                                 int sh) {
  PixelData result;
  result.width = sw;
  result.height = sh;
  result.data = nullptr;
  result.data_len = 0;

  if (sw <= 0 || sh <= 0) {
    return result;
  }
  size_t total = static_cast<size_t>(sw) * static_cast<size_t>(sh) * 4u;
  result.data = static_cast<uint8_t*>(calloc(total, 1u));
  if (result.data == nullptr) {
    return result;
  }
  result.data_len = total;

  SurfaceView view;
  if (!RenderBackend::lock_surface_read(ctx, &view) ||
      view.pixels == nullptr) {
    return result;
  }

  for (int y = 0; y < sh; y++) {
    int64_t src_y = static_cast<int64_t>(sy) + static_cast<int64_t>(y);
    for (int x = 0; x < sw; x++) {
      int64_t src_x = static_cast<int64_t>(sx) + static_cast<int64_t>(x);
      size_t dst_idx =
          (static_cast<size_t>(y) * static_cast<size_t>(sw) +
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
        result.data[dst_idx + 0] = r;
        result.data[dst_idx + 1] = g;
        result.data[dst_idx + 2] = b;
        result.data[dst_idx + 3] = 255;
      } else {
        result.data[dst_idx + 0] =
            static_cast<uint8_t>((r * 255u + a / 2u) / a);
        result.data[dst_idx + 1] =
            static_cast<uint8_t>((g * 255u + a / 2u) / a);
        result.data[dst_idx + 2] =
            static_cast<uint8_t>((b * 255u + a / 2u) / a);
        result.data[dst_idx + 3] = a;
      }
    }
  }
  return result;
}

void context_put_image_data(RenderCtxHandle* ctx, const PixelData* data, int dx,
                            int dy, const RectI* dirty_rect) {
  if (data == nullptr || data->data == nullptr || data->width <= 0 ||
      data->height <= 0 || dirty_rect == nullptr) {
    return;
  }

  SurfaceView view;
  if (!RenderBackend::lock_surface_write(ctx, &view) ||
      view.pixels == nullptr) {
    return;
  }

  int start_x = dirty_rect->x > 0 ? dirty_rect->x : 0;
  int start_y = dirty_rect->y > 0 ? dirty_rect->y : 0;
  int64_t raw_end_x =
      static_cast<int64_t>(dirty_rect->x) + static_cast<int64_t>(dirty_rect->w);
  int64_t raw_end_y =
      static_cast<int64_t>(dirty_rect->y) + static_cast<int64_t>(dirty_rect->h);
  int end_x = raw_end_x > data->width
                  ? data->width
                  : (raw_end_x < 0 ? 0 : static_cast<int>(raw_end_x));
  int end_y = raw_end_y > data->height
                  ? data->height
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
          (static_cast<size_t>(y) * static_cast<size_t>(data->width) +
           static_cast<size_t>(x)) *
          4u;
      if (src_idx + 3u >= data->data_len) {
        continue;
      }

      uint8_t r = data->data[src_idx + 0];
      uint8_t g = data->data[src_idx + 1];
      uint8_t b = data->data[src_idx + 2];
      uint8_t a = data->data[src_idx + 3];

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
        dst[0] = static_cast<uint8_t>((static_cast<uint32_t>(b) * a + 127u) /
                                      255u);
        dst[1] = static_cast<uint8_t>((static_cast<uint32_t>(g) * a + 127u) /
                                      255u);
        dst[2] = static_cast<uint8_t>((static_cast<uint32_t>(r) * a + 127u) /
                                      255u);
        dst[3] = a;
      }
    }
  }
}

void context_set_line_dash(RenderCtxHandle* ctx, const double* segments,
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

double* context_get_line_dash(const RenderCtxHandle* ctx, size_t* out_count) {
  *out_count = 0;
  DashArray dash;
  RenderBackend::get_stroke_dash(ctx, &dash);
  size_t n = dash.size();
  if (n == 0) {
    return nullptr;
  }
  double* out = static_cast<double*>(malloc(n * sizeof(double)));
  if (out == nullptr) {
    return nullptr;
  }
  const double* src = dash.data();
  for (size_t i = 0; i < n; i++) {
    out[i] = src[i];
  }
  *out_count = n;
  return out;
}

bool surface_init_and_resize(RenderSurface* surf, int init_w, int init_h,
                             int next_w, int next_h) {
  if (init_w > kMaxCanvasDim || init_h > kMaxCanvasDim ||
      next_w > kMaxCanvasDim || next_h > kMaxCanvasDim) {
    return false;
  }
  if (init_w > 0 && init_h > 0) {
    if (!surf->create(init_w, init_h)) {
      return false;
    }
    surf->clear_all();
  }
  if (next_w > 0 && next_h > 0) {
    if (!surf->create(next_w, next_h)) {
      surf->reset();
      return false;
    }
    surf->clear_all();
  } else {
    surf->reset();
  }
  return true;
}

}  // namespace qps
