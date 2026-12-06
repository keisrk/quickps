#include <libquickps/canvas/context.h>
#include <libquickps/canvas/context_ops_c.h>
#include <stdlib.h>

#include <libquickps/canvas/context_ops.hpp>
#include <libquickps/canvas/render_backend.hpp>

namespace qps {

static qps_bl_ctx_ref_t& as_bl_ref(RenderCtxHandle& ctx) {
  return reinterpret_cast<qps_bl_ctx_ref_t&>(ctx);
}

static const qps_bl_ctx_ref_t& as_const_bl_ref(const RenderCtxHandle& ctx) {
  return reinterpret_cast<const qps_bl_ctx_ref_t&>(ctx);
}

/* --- DashArray backend (Blend2D production implementation) --- */

void* RenderBackend::dash_create() {
  void* impl = malloc(sizeof(BLArrayCore));
  if (impl != nullptr) {
    bl_array_init(static_cast<BLArrayCore*>(impl),
                  BL_OBJECT_TYPE_ARRAY_FLOAT64);
  }
  return impl;
}

void RenderBackend::dash_destroy(void* impl) {
  if (impl != nullptr) {
    bl_array_destroy(static_cast<BLArrayCore*>(impl));
    free(impl);
  }
}

void RenderBackend::dash_reserve(void* impl, size_t n) {
  if (impl != nullptr) {
    bl_array_reserve(static_cast<BLArrayCore*>(impl), n);
  }
}

void RenderBackend::dash_append(void* impl, const double* items, size_t n) {
  if (impl != nullptr) {
    bl_array_append_data(static_cast<BLArrayCore*>(impl), items, n);
  }
}

void RenderBackend::dash_assign(void* impl, const double* items, size_t n) {
  if (impl != nullptr) {
    bl_array_assign_data(static_cast<BLArrayCore*>(impl), items, n);
  }
}

size_t RenderBackend::dash_size(const void* impl) {
  if (impl == nullptr) {
    return 0;
  }
  return bl_array_get_size(static_cast<const BLArrayCore*>(impl));
}

const double* RenderBackend::dash_data(const void* impl) {
  if (impl == nullptr) {
    return nullptr;
  }
  return static_cast<const double*>(
      bl_array_get_data(static_cast<const BLArrayCore*>(impl)));
}

/* --- RenderSurface backend (Blend2D production implementation) --- */

void* RenderBackend::surface_create_handle() {
  void* impl = malloc(sizeof(BLImageCore));
  if (impl != nullptr) {
    bl_image_init(static_cast<BLImageCore*>(impl));
  }
  return impl;
}

void RenderBackend::surface_destroy_handle(void* impl) {
  if (impl != nullptr) {
    bl_image_destroy(static_cast<BLImageCore*>(impl));
    free(impl);
  }
}

bool RenderBackend::surface_alloc(void* impl, int w, int h) {
  if (impl == nullptr || w <= 0 || h <= 0) {
    return false;
  }
  return bl_image_create(static_cast<BLImageCore*>(impl), w, h,
                         BL_FORMAT_PRGB32) == BL_SUCCESS;
}

void RenderBackend::surface_reset(void* impl) {
  if (impl != nullptr) {
    bl_image_reset(static_cast<BLImageCore*>(impl));
  }
}

void RenderBackend::surface_clear_all(void* impl) {
  if (impl == nullptr) {
    return;
  }
  BLContextCore tmp;
  bl_context_init_as(&tmp, static_cast<BLImageCore*>(impl), nullptr);
  bl_context_clear_all(&tmp);
  bl_context_end(&tmp);
  bl_context_destroy(&tmp);
}

/* --- RenderBackend (Blend2D production implementation) --- */

bool RenderBackend::lock_surface_read(RenderCtxHandle& ctx, SurfaceView& out) {
  qps_bl_ctx_ref_t& ref = as_bl_ref(ctx);
  if (ref.bl_ctx == nullptr || ref.bl_surface == nullptr) {
    return false;
  }
  BLImageData probe;
  if (bl_image_get_data(ref.bl_surface, &probe) != BL_SUCCESS ||
      probe.size.w <= 0 || probe.size.h <= 0) {
    return false;
  }
  bl_context_flush(ref.bl_ctx, BL_CONTEXT_FLUSH_SYNC);
  BLImageData img_data;
  if (bl_image_get_data(ref.bl_surface, &img_data) != BL_SUCCESS ||
      img_data.pixel_data == nullptr) {
    return false;
  }
  out.pixels = static_cast<uint8_t*>(img_data.pixel_data);
  out.width = img_data.size.w;
  out.height = img_data.size.h;
  out.stride = img_data.stride;
  return true;
}

bool RenderBackend::lock_surface_write(RenderCtxHandle& ctx, SurfaceView& out) {
  qps_bl_ctx_ref_t& ref = as_bl_ref(ctx);
  if (ref.bl_ctx == nullptr || ref.bl_surface == nullptr) {
    return false;
  }
  BLImageData probe;
  if (bl_image_get_data(ref.bl_surface, &probe) != BL_SUCCESS ||
      probe.size.w <= 0 || probe.size.h <= 0) {
    return false;
  }
  bl_context_flush(ref.bl_ctx, BL_CONTEXT_FLUSH_SYNC);
  BLImageData img_data;
  if (bl_image_make_mutable(ref.bl_surface, &img_data) != BL_SUCCESS ||
      img_data.pixel_data == nullptr) {
    return false;
  }
  out.pixels = static_cast<uint8_t*>(img_data.pixel_data);
  out.width = img_data.size.w;
  out.height = img_data.size.h;
  out.stride = img_data.stride;
  return true;
}

void RenderBackend::set_stroke_dash(RenderCtxHandle& ctx,
                                    const DashArray& dash) {
  qps_bl_ctx_ref_t& ref = as_bl_ref(ctx);
  if (ref.bl_ctx != nullptr && dash.raw_impl() != nullptr) {
    bl_context_set_stroke_dash_array(
        ref.bl_ctx, static_cast<const BLArrayCore*>(dash.raw_impl()));
  }
}

void RenderBackend::get_stroke_dash(const RenderCtxHandle& ctx,
                                    DashArray& out_dash) {
  const qps_bl_ctx_ref_t& ref = as_const_bl_ref(ctx);
  if (ref.bl_ctx != nullptr && out_dash.raw_impl() != nullptr) {
    bl_context_get_stroke_dash_array(
        ref.bl_ctx, static_cast<BLArrayCore*>(out_dash.raw_impl()));
  }
}

}  // namespace qps

extern "C" {

qps_image_data_t qps_context_op_get_image_data(qps_bl_ctx_ref_t* ref, int sx,
                                               int sy, int sw, int sh) {
  qps_image_data_t out;
  out.width = sw;
  out.height = sh;
  out.data = nullptr;
  out.data_len = 0;
  if (ref == nullptr) {
    return out;
  }
  qps::OwnedBuf<uint8_t> pixels;
  size_t len = 0;
  qps_status_t err = qps::context_get_image_data(
      *reinterpret_cast<qps::RenderCtxHandle*>(ref), sx, sy, sw, sh, pixels,
      len);
  if (err == QPS_OK) {
    out.data = pixels.release();
    out.data_len = len;
  }
  return out;
}

void qps_context_op_put_image_data(qps_bl_ctx_ref_t* ref,
                                   const qps_image_data_t* data, int dx, int dy,
                                   const BLRectI* dirty_rect) {
  if (ref == nullptr || data == nullptr || dirty_rect == nullptr) {
    return;
  }
  qps::PixelData pd;
  pd.width = data->width;
  pd.height = data->height;
  pd.data = data->data;
  pd.data_len = data->data_len;
  qps::RectI rect;
  rect.x = dirty_rect->x;
  rect.y = dirty_rect->y;
  rect.w = dirty_rect->w;
  rect.h = dirty_rect->h;
  qps::context_put_image_data(*reinterpret_cast<qps::RenderCtxHandle*>(ref), pd,
                              dx, dy, rect);
}

void qps_context_op_set_line_dash(qps_bl_ctx_ref_t* ref, const double* segments,
                                  size_t count) {
  if (ref == nullptr) {
    return;
  }
  qps::context_set_line_dash(*reinterpret_cast<qps::RenderCtxHandle*>(ref),
                             segments, count);
}

double* qps_context_op_get_line_dash(const qps_bl_ctx_ref_t* ref,
                                     size_t* out_count) {
  if (out_count != nullptr) {
    *out_count = 0;
  }
  if (ref == nullptr) {
    return nullptr;
  }
  qps::OwnedBuf<double> segs;
  size_t count = 0;
  qps_status_t err = qps::context_get_line_dash(
      *reinterpret_cast<const qps::RenderCtxHandle*>(ref), segs, count);
  if (err != QPS_OK) {
    return nullptr;
  }
  if (out_count != nullptr) {
    *out_count = count;
  }
  return segs.release();
}

}  // extern "C"
