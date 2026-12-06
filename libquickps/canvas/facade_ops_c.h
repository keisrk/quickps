#ifndef QUICKPS_CANVAS_FACADE_OPS_C_H_
#define QUICKPS_CANVAS_FACADE_OPS_C_H_

#include <libquickps/canvas/context.h>
#include <quickjs.h>

#ifdef __cplusplus
extern "C" {
#endif

JSValue qps_facade_op_c2d_create_image_data(JSContext *ctx, int argc,
                                            JSValueConst *argv);
JSValue qps_facade_op_c2d_set_line_dash(JSContext *ctx, qps_context_t *c2d,
                                        int argc, JSValueConst *argv);
JSValue qps_facade_op_c2d_get_line_dash(JSContext *ctx,
                                        const qps_context_t *c2d, int argc);
JSValue qps_facade_op_canvas_to_data_url(JSContext *ctx,
                                         const qps_canvas_t *cvs, int argc,
                                         JSValueConst *argv);
JSValue qps_facade_op_canvas_write(JSContext *ctx, const qps_canvas_t *cvs,
                                   int argc, JSValueConst *argv);

#ifdef __cplusplus
}
#endif

#endif /* QUICKPS_CANVAS_FACADE_OPS_C_H_ */
