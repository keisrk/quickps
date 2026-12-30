#include <stdlib.h>

#include "libquickps/canvas/bl.h"
#include "libquickps/canvas/context.h"
#include "libquickps/canvas/render_backend.h"

namespace qps {

/* --- DashArray backend (Blend2D production implementation) --- */

void* RenderBackend::DashCreate() {
  void* impl = malloc(sizeof(BLArrayCore));
  if (impl != nullptr) {
    bl_array_init(static_cast<BLArrayCore*>(impl),
                  BL_OBJECT_TYPE_ARRAY_FLOAT64);
  }
  return impl;
}

void RenderBackend::DashDestroy(void* impl) {
  if (impl != nullptr) {
    bl_array_destroy(static_cast<BLArrayCore*>(impl));
    free(impl);
  }
}

void RenderBackend::DashReserve(void* impl, size_t n) {
  if (impl != nullptr) {
    bl_array_reserve(static_cast<BLArrayCore*>(impl), n);
  }
}

void RenderBackend::DashAppend(void* impl, const double* items, size_t n) {
  if (impl != nullptr) {
    bl_array_append_data(static_cast<BLArrayCore*>(impl), items, n);
  }
}

void RenderBackend::DashAssign(void* impl, const double* items, size_t n) {
  if (impl != nullptr) {
    bl_array_assign_data(static_cast<BLArrayCore*>(impl), items, n);
  }
}

size_t RenderBackend::DashSize(const void* impl) {
  if (impl == nullptr) {
    return 0;
  }
  return bl_array_get_size(static_cast<const BLArrayCore*>(impl));
}

const double* RenderBackend::DashData(const void* impl) {
  if (impl == nullptr) {
    return nullptr;
  }
  return static_cast<const double*>(
      bl_array_get_data(static_cast<const BLArrayCore*>(impl)));
}

/* --- RenderSurface backend (Blend2D production implementation) --- */

void* RenderBackend::SurfaceCreateHandle() {
  void* impl = malloc(sizeof(BLImageCore));
  if (impl != nullptr) {
    bl_image_init(static_cast<BLImageCore*>(impl));
  }
  return impl;
}

void RenderBackend::SurfaceDestroyHandle(void* impl) {
  if (impl != nullptr) {
    bl_image_destroy(static_cast<BLImageCore*>(impl));
    free(impl);
  }
}

bool RenderBackend::SurfaceAlloc(void* impl, int w, int h) {
  if (impl == nullptr || w <= 0 || h <= 0) {
    return false;
  }
  return bl_image_create(static_cast<BLImageCore*>(impl), w, h,
                         BL_FORMAT_PRGB32) == BL_SUCCESS;
}

void RenderBackend::SurfaceReset(void* impl) {
  if (impl != nullptr) {
    bl_image_reset(static_cast<BLImageCore*>(impl));
  }
}

void RenderBackend::SurfaceClearAll(void* impl) {
  if (impl == nullptr) {
    return;
  }
  BLContextCore tmp;
  bl_context_init_as(&tmp, static_cast<BLImageCore*>(impl), nullptr);
  bl_context_clear_all(&tmp);
  bl_context_end(&tmp);
  bl_context_destroy(&tmp);
}

bool RenderBackend::SurfaceReadFromFile(void* impl, const char* path) {
  if (impl == nullptr || path == nullptr) {
    return false;
  }
  return bl_image_read_from_file(static_cast<BLImageCore*>(impl), path,
                                 nullptr) == BL_SUCCESS;
}

bool RenderBackend::SurfaceReadFromData(void* impl, const uint8_t* data,
                                        size_t len) {
  if (impl == nullptr || data == nullptr || len == 0) {
    return false;
  }
  return bl_image_read_from_data(static_cast<BLImageCore*>(impl), data, len,
                                 nullptr) == BL_SUCCESS;
}

bool RenderBackend::SurfaceGetSize(const void* impl, int& out_w, int& out_h) {
  if (impl == nullptr) {
    out_w = 0;
    out_h = 0;
    return false;
  }
  BLImageData data;
  if (bl_image_get_data(static_cast<const BLImageCore*>(impl), &data) !=
      BL_SUCCESS) {
    out_w = 0;
    out_h = 0;
    return false;
  }
  out_w = data.size.w;
  out_h = data.size.h;
  return true;
}

/* --- RenderBackend (Blend2D production implementation) --- */

bool RenderBackend::LockSurfaceRead(RenderCtxHandle& ctx, SurfaceView& out) {
  if (ctx.bl_ctx == nullptr || ctx.bl_surface == nullptr) {
    return false;
  }
  BLImageData probe;
  if (bl_image_get_data(ctx.bl_surface, &probe) != BL_SUCCESS ||
      probe.size.w <= 0 || probe.size.h <= 0) {
    return false;
  }
  bl_context_flush(ctx.bl_ctx, BL_CONTEXT_FLUSH_SYNC);
  BLImageData img_data;
  if (bl_image_get_data(ctx.bl_surface, &img_data) != BL_SUCCESS ||
      img_data.pixel_data == nullptr) {
    return false;
  }
  out.pixels = static_cast<uint8_t*>(img_data.pixel_data);
  out.width = img_data.size.w;
  out.height = img_data.size.h;
  out.stride = img_data.stride;
  return true;
}

bool RenderBackend::LockSurfaceWrite(RenderCtxHandle& ctx, SurfaceView& out) {
  if (ctx.bl_ctx == nullptr || ctx.bl_surface == nullptr) {
    return false;
  }
  BLImageData probe;
  if (bl_image_get_data(ctx.bl_surface, &probe) != BL_SUCCESS ||
      probe.size.w <= 0 || probe.size.h <= 0) {
    return false;
  }
  bl_context_flush(ctx.bl_ctx, BL_CONTEXT_FLUSH_SYNC);
  BLImageData img_data;
  if (bl_image_make_mutable(ctx.bl_surface, &img_data) != BL_SUCCESS ||
      img_data.pixel_data == nullptr) {
    return false;
  }
  out.pixels = static_cast<uint8_t*>(img_data.pixel_data);
  out.width = img_data.size.w;
  out.height = img_data.size.h;
  out.stride = img_data.stride;
  return true;
}

void RenderBackend::SetStrokeDash(RenderCtxHandle& ctx, const DashArray& dash) {
  if (ctx.bl_ctx != nullptr && dash.raw_impl() != nullptr) {
    size_t n = dash.size();
    const double* src = dash.data();
    if (n == 0 || src == nullptr) {
      bl_context_reset_stroke_dash_array(ctx.bl_ctx);
      return;
    }
    qps::BlArray f32_dash(BL_OBJECT_TYPE_ARRAY_FLOAT32);
    bl_array_reserve(f32_dash.raw(), n);
    for (size_t i = 0; i < n; i++) {
      bl_array_append_f32(f32_dash.raw(), static_cast<float>(src[i]));
    }
    bl_context_set_stroke_dash_array_object(ctx.bl_ctx, f32_dash.raw());
  }
}

void RenderBackend::GetStrokeDash(const RenderCtxHandle& ctx,
                                  DashArray& out_dash) {
  if (ctx.bl_ctx != nullptr && out_dash.raw_impl() != nullptr) {
    qps::BlStrokeOptions opts;
    bl_context_get_stroke_options(ctx.bl_ctx, opts.raw());
    BLArrayCore* dst = static_cast<BLArrayCore*>(out_dash.raw_impl());
    bl_array_clear(dst);
    size_t n = bl_stroke_options_get_dash_count(opts.raw());
    const float* src = bl_stroke_options_get_dash_array(opts.raw());
    if (n > 0 && src != nullptr) {
      bl_array_reserve(dst, n);
      for (size_t i = 0; i < n; i++) {
        bl_array_append_f64(dst, static_cast<double>(src[i]));
      }
    }
  }
}

}  // namespace qps
