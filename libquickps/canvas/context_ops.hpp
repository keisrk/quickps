#ifndef QUICKPS_CANVAS_CONTEXT_OPS_HPP_
#define QUICKPS_CANVAS_CONTEXT_OPS_HPP_

#include <libquickps/canvas/render_backend.hpp>
#include <libquickps/owned.hpp>

namespace qps {

static const int kMaxCanvasDim = 16384;

bool context_get_image_data(RenderCtxHandle& ctx, int sx, int sy, int sw,
                            int sh, OwnedBuf<uint8_t>& out_pixels,
                            size_t& out_len);
void context_put_image_data(RenderCtxHandle& ctx, const PixelData& data, int dx,
                            int dy, const RectI& dirty_rect);
void context_set_line_dash(RenderCtxHandle& ctx, const double* segments,
                           size_t count);
bool context_get_line_dash(const RenderCtxHandle& ctx,
                           OwnedBuf<double>& out_segs, size_t& out_count);

/* RAII canvas surface lifecycle (creation + resize + teardown under OOM). */
bool surface_init_and_resize(RenderSurface& surf, int init_w, int init_h,
                             int next_w, int next_h);

}  // namespace qps

#endif  // QUICKPS_CANVAS_CONTEXT_OPS_HPP_
