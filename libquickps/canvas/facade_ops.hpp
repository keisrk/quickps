#ifndef QUICKPS_CANVAS_FACADE_OPS_HPP_
#define QUICKPS_CANVAS_FACADE_OPS_HPP_

#include <libquickps/canvas/js_backend.hpp>

namespace qps {

JsVal facade_c2d_create_image_data(JsCtx& ctx, int argc, const JsVal* argv);
JsVal facade_c2d_set_line_dash(JsCtx& ctx, Context2dHandle& c2d, int argc,
                               const JsVal* argv);
JsVal facade_c2d_get_line_dash(JsCtx& ctx, const Context2dHandle& c2d,
                               int argc);
JsVal facade_canvas_to_data_url(JsCtx& ctx, const CanvasHandle& cvs, int argc,
                                const JsVal* argv);
JsVal facade_canvas_write(JsCtx& ctx, const CanvasHandle& cvs, int argc,
                          const JsVal* argv);

}  // namespace qps

#endif  // QUICKPS_CANVAS_FACADE_OPS_HPP_
