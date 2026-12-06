#ifndef QUICKPS_CANVAS_FACADE_H_
#define QUICKPS_CANVAS_FACADE_H_

#include <quickjs.h>

#include "libquickps/canvas/context.h"
#include "libquickps/canvas/image.h"

namespace qps {

// Register the native 'canvas' ES module (Canvas, CanvasRenderingContext2D,
// Image, createCanvas) in `ctx`.
void RegisterCanvasModule(JSContext* ctx);

/* Register individual constructors in `ctx` (idempotent per runtime/context).
 * Returns a new JSValue reference to the constructor/function. */
JSValue RegisterCanvasClass(JSContext* ctx);
JSValue RegisterContext2dClass(JSContext* ctx);
JSValue RegisterImageClass(JSContext* ctx);
JSValue NewCreateCanvasFn(JSContext* ctx);

/* Extract opaque C pointers from JS values (returns nullptr on type mismatch).
 */
Canvas* JsGetCanvas(JSContext* ctx, JSValueConst val);
Context* JsGetContext2d(JSContext* ctx, JSValueConst val);
Image* JsGetImage(JSContext* ctx, JSValueConst val);

}  // namespace qps

#endif  // QUICKPS_CANVAS_FACADE_H_
