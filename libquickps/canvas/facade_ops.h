#ifndef QUICKPS_CANVAS_FACADE_OPS_H_
#define QUICKPS_CANVAS_FACADE_OPS_H_

#include "libquickps/canvas/js_backend.h"

namespace qps {

JsVal FacadeC2dCreateImageData(JsCtx& ctx, int argc,
                               const JsVal* QPS_NULLABLE argv);
JsVal FacadeC2dSetLineDash(JsCtx& ctx, Context2dHandle& c2d, int argc,
                           const JsVal* QPS_NULLABLE argv);
JsVal FacadeC2dGetLineDash(JsCtx& ctx, const Context2dHandle& c2d, int argc);
JsVal FacadeCanvasToDataUrl(JsCtx& ctx, const CanvasHandle& cvs, int argc,
                            const JsVal* QPS_NULLABLE argv);
JsVal FacadeCanvasWrite(JsCtx& ctx, const CanvasHandle& cvs, int argc,
                        const JsVal* QPS_NULLABLE argv);

}  // namespace qps

#endif  // QUICKPS_CANVAS_FACADE_OPS_H_
