#ifndef QUICKPS_CANVAS_FACADE_H_
#define QUICKPS_CANVAS_FACADE_H_

#include <quickjs.h>

#include "libquickps/canvas/context.h"
#include "libquickps/canvas/image.h"

/* Register the native 'canvas' ES module (Canvas, CanvasRenderingContext2D,
 * Image, createCanvas) in `ctx`. */
void qps_register_canvas_module(JSContext* ctx);

/* Register individual constructors in `ctx` (idempotent per runtime/context).
 * Returns a new JSValue reference to the constructor/function. */
JSValue qps_register_canvas_class(JSContext* ctx);
JSValue qps_register_context2d_class(JSContext* ctx);
JSValue qps_register_image_class(JSContext* ctx);
JSValue qps_new_create_canvas_fn(JSContext* ctx);

/* Extract opaque C pointers from JS values (returns NULL on type mismatch). */
qps_canvas_t* qps_js_get_canvas(JSContext* ctx, JSValueConst val);
qps_context_t* qps_js_get_context2d(JSContext* ctx, JSValueConst val);
qps_image_t* qps_js_get_image(JSContext* ctx, JSValueConst val);

#endif /* QUICKPS_CANVAS_FACADE_H_ */
