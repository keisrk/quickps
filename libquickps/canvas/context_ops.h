#ifndef QUICKPS_CANVAS_CONTEXT_OPS_H_
#define QUICKPS_CANVAS_CONTEXT_OPS_H_

#include "libquickps/canvas/render_backend.h"
#include "libquickps/owned.h"

namespace qps {

QPS_NODISCARD qps::Status ContextGetImageData(RenderCtxHandle& ctx, int sx,
                                              int sy, int sw, int sh,
                                              UniquePtr<uint8_t>& out_pixels,
                                              size_t& out_len);
void ContextPutImageData(RenderCtxHandle& ctx, const PixelData& data, int dx,
                         int dy, const RectI& dirty_rect);
void ContextSetLineDash(RenderCtxHandle& ctx,
                        const double* QPS_NULLABLE segments, size_t count);
QPS_NODISCARD qps::Status ContextGetLineDash(const RenderCtxHandle& ctx,
                                             UniquePtr<double>& out_segs,
                                             size_t& out_count);

/* RAII canvas surface lifecycle (creation + resize + teardown under OOM). */
QPS_NODISCARD qps::Status SurfaceInitAndResize(RenderSurface& surf, int init_w,
                                               int init_h, int next_w,
                                               int next_h);

}  // namespace qps

#endif  // QUICKPS_CANVAS_CONTEXT_OPS_H_
