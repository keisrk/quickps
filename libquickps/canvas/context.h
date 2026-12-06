#ifndef QUICKPS_CANVAS_CONTEXT_H_
#define QUICKPS_CANVAS_CONTEXT_H_

#include <blend2d/blend2d.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "libquickps/canvas/font.h"
#include "libquickps/canvas/status.h"
#include "libquickps/canvas/style.h"

namespace qps {

struct Canvas;
struct Context;

using OnDrawFn = void (*)(Canvas* canvas, void* user_data);

struct ImageData {
  int width;
  int height;
  uint8_t* data;  // RGBA, size = width * height * 4; caller frees with free()
  size_t data_len;
};

struct TextMetrics {
  double width;
  double actual_bounding_box_left;
  double actual_bounding_box_right;
  double actual_bounding_box_ascent;
  double actual_bounding_box_descent;
  double font_bounding_box_ascent;
  double font_bounding_box_descent;
  double em_height_ascent;
  double em_height_descent;
};

/* --- Canvas --- */
Canvas* CanvasCreate(int width, int height);
void CanvasDestroy(Canvas* canvas);

BLImageCore* CanvasSurface(Canvas* canvas);
const BLImageCore* CanvasSurfaceConst(const Canvas* canvas);
int CanvasWidth(const Canvas* canvas);
int CanvasHeight(const Canvas* canvas);
void CanvasSetWidth(Canvas* canvas, int width);
void CanvasSetHeight(Canvas* canvas, int height);
const char* CanvasGetAttribute(const Canvas* canvas, const char* attr);
bool CanvasHasAttribute(const Canvas* canvas, const char* attr);
bool CanvasWrite(const Canvas* canvas, const char* path);
/* Returns newly allocated NUL-terminated data URL (caller frees). */
char* CanvasToDataUrl(const Canvas* canvas, const char* type);
void CanvasSetOnDraw(Canvas* canvas, OnDrawFn fn, void* user_data);
void CanvasInvokeOnDraw(Canvas* canvas);

/* --- Context2D --- */
Context* ContextCreate(Canvas* canvas);
void ContextDestroy(Context* ctx);

Canvas* ContextCanvas(const Context* ctx);
void ContextDetachCanvas(Context* ctx);
void ContextRebind(Context* ctx);
BLContextCore* ContextBl(Context* ctx);

bool ContextSave(Context* ctx);
void ContextRestore(Context* ctx);
void ContextScale(Context* ctx, double x, double y);
void ContextRotate(Context* ctx, double angle);
void ContextTranslate(Context* ctx, double x, double y);
void ContextTransform(Context* ctx, double a, double b, double c, double d,
                      double e, double f);
void ContextSetTransform(Context* ctx, double a, double b, double c, double d,
                         double e, double f);

void ContextCreateLinearGradient(Context* ctx, double x0, double y0, double x1,
                                 double y1, Style* out_style);
void ContextCreateRadialGradient(Context* ctx, double x0, double y0, double r0,
                                 double x1, double y1, double r1,
                                 Style* out_style);
void ContextCreatePattern(Context* ctx, const Canvas* image,
                          const char* repetition, Style* out_style);

void ContextClearRect(Context* ctx, double x, double y, double w, double h);
void ContextFillRect(Context* ctx, double x, double y, double w, double h);
void ContextStrokeRect(Context* ctx, double x, double y, double w, double h);

void ContextBeginPath(Context* ctx);
void ContextClosePath(Context* ctx);
void ContextMoveTo(Context* ctx, double x, double y);
void ContextLineTo(Context* ctx, double x, double y);
void ContextQuadraticCurveTo(Context* ctx, double cpx, double cpy, double x,
                             double y);
void ContextBezierCurveTo(Context* ctx, double cp1x, double cp1y, double cp2x,
                          double cp2y, double x, double y);
/* Returns false if radius < 0 (caller should throw). */
bool ContextArcTo(Context* ctx, double x1, double y1, double x2, double y2,
                  double radius);
void ContextRect(Context* ctx, double x, double y, double w, double h);
/* Returns false if radius < 0 (caller should throw). */
bool ContextArc(Context* ctx, double x, double y, double radius,
                double start_angle, double end_angle, bool anticlockwise);

void ContextFill(Context* ctx, const char* fill_rule);
void ContextStroke(Context* ctx);
void ContextClip(Context* ctx, const char* fill_rule);
bool ContextIsPointInPath(Context* ctx, double x, double y,
                          const char* fill_rule);

void ContextFillText(Context* ctx, const char* text, double x, double y,
                     bool has_max_width, double max_width);
void ContextStrokeText(Context* ctx, const char* text, double x, double y,
                       bool has_max_width, double max_width);
TextMetrics ContextMeasureText(Context* ctx, const char* text);

void ContextDrawImageXy(Context* ctx, const BLImageCore* image, double dx,
                        double dy);
void ContextDrawImageRect(Context* ctx, const BLImageCore* image,
                          const BLRect* dst);
void ContextDrawImageSub(Context* ctx, const BLImageCore* image,
                         const BLRect* dst, const BLRectI* src);

ImageData ContextGetImageData(Context* ctx, int sx, int sy, int sw, int sh);
void ContextPutImageData(Context* ctx, const ImageData* data, int dx, int dy,
                         const BLRectI* dirty_rect);

bool ContextGetImageSmoothingEnabled(const Context* ctx);
void ContextSetImageSmoothingEnabled(Context* ctx, bool enabled);

void ContextSetLineDash(Context* ctx, const double* segments, size_t count);
/* Allocates and returns array of doubles (caller frees). Sets *out_count. */
double* ContextGetLineDash(const Context* ctx, size_t* out_count);
double ContextGetLineDashOffset(const Context* ctx);
void ContextSetLineDashOffset(Context* ctx, double offset);

double ContextGetLineWidth(const Context* ctx);
void ContextSetLineWidth(Context* ctx, double width);
const char* ContextGetLineCap(const Context* ctx);
void ContextSetLineCap(Context* ctx, const char* cap);
const char* ContextGetLineJoin(const Context* ctx);
void ContextSetLineJoin(Context* ctx, const char* join);
double ContextGetMiterLimit(const Context* ctx);
void ContextSetMiterLimit(Context* ctx, double limit);
double ContextGetGlobalAlpha(const Context* ctx);
void ContextSetGlobalAlpha(Context* ctx, double alpha);
const char* ContextGetGlobalCompositeOperation(const Context* ctx);
void ContextSetGlobalCompositeOperation(Context* ctx, const char* op);

const char* ContextGetFont(const Context* ctx);
void ContextSetFont(Context* ctx, const char* font);
const char* ContextGetTextAlign(const Context* ctx);
void ContextSetTextAlign(Context* ctx, const char* align);
const char* ContextGetTextBaseline(const Context* ctx);
void ContextSetTextBaseline(Context* ctx, const char* baseline);
const char* ContextGetDirection(const Context* ctx);
void ContextSetDirection(Context* ctx, const char* dir);
const char* ContextGetLetterSpacing(const Context* ctx);
void ContextSetLetterSpacing(Context* ctx, const char* spacing);

void ContextGetFillStyle(const Context* ctx, Style* out_style);
void ContextSetFillStyle(Context* ctx, const Style* style);
void ContextSetFillColor(Context* ctx, qps::Color color);
void ContextGetStrokeStyle(const Context* ctx, Style* out_style);
void ContextSetStrokeStyle(Context* ctx, const Style* style);
void ContextSetStrokeColor(Context* ctx, qps::Color color);

}  // namespace qps

#endif  // QUICKPS_CANVAS_CONTEXT_H_
