#ifndef QUICKPS_CANVAS_CONTEXT_H_
#define QUICKPS_CANVAS_CONTEXT_H_

#include <blend2d/blend2d.h>
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "libquickps/canvas/context_ops.h"
#include "libquickps/canvas/font.h"
#include "libquickps/canvas/status.h"
#include "libquickps/canvas/style.h"

namespace qps {

struct Canvas;
struct Context;

using OnDrawFn = void (*)(Canvas& canvas, void* QPS_NULLABLE user_data);

// Non-owning view over an RGBA pixel buffer (size = width * height * 4).
struct ImageData {
  int width;
  int height;
  uint8_t* QPS_NULLABLE data;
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

// --- Canvas ---
void CanvasDestroy(Canvas* QPS_NULLABLE canvas);

class OwnedCanvas {
  Canvas* QPS_NULLABLE ptr_;

 public:
  OwnedCanvas() : ptr_(nullptr) {}
  explicit OwnedCanvas(Canvas* QPS_NULLABLE p) : ptr_(p) {}
  ~OwnedCanvas() {
    if (ptr_ != nullptr) {
      CanvasDestroy(ptr_);
    }
  }
  OwnedCanvas(const OwnedCanvas&) = delete;
  OwnedCanvas& operator=(const OwnedCanvas&) = delete;

  Canvas* QPS_NULLABLE get() const { return ptr_; }
  bool ok() const { return ptr_ != nullptr; }
  Canvas& operator*() const { return *ptr_; }
  Canvas* QPS_NULLABLE operator->() const { return ptr_; }

  Canvas* QPS_NULLABLE release() {
    Canvas* out = ptr_;
    ptr_ = nullptr;
    return out;
  }

  void reset(Canvas* QPS_NULLABLE p = nullptr) {
    if (ptr_ != p) {
      if (ptr_ != nullptr) {
        CanvasDestroy(ptr_);
      }
      ptr_ = p;
    }
  }

  void swap(OwnedCanvas& other) {
    Canvas* tmp = ptr_;
    ptr_ = other.ptr_;
    other.ptr_ = tmp;
  }
};

class DataUrl {
  char* QPS_NULLABLE ptr_;

 public:
  DataUrl() : ptr_(nullptr) {}
  explicit DataUrl(char* QPS_NULLABLE p) : ptr_(p) {}
  ~DataUrl() { free(ptr_); }
  DataUrl(const DataUrl&) = delete;
  DataUrl& operator=(const DataUrl&) = delete;

  char* QPS_NULLABLE get() const { return ptr_; }
  const char* QPS_NULLABLE c_str() const { return ptr_; }
  bool ok() const { return ptr_ != nullptr; }

  char* QPS_NULLABLE release() {
    char* out = ptr_;
    ptr_ = nullptr;
    return out;
  }

  void reset(char* QPS_NULLABLE p = nullptr) {
    if (ptr_ != p) {
      free(ptr_);
      ptr_ = p;
    }
  }

  void swap(DataUrl& other) {
    char* tmp = ptr_;
    ptr_ = other.ptr_;
    other.ptr_ = tmp;
  }
};

QPS_NODISCARD Status CanvasCreate(int width, int height, OwnedCanvas& out);

BLImageCore* QPS_NONNULL CanvasSurface(Canvas& canvas);
const BLImageCore* QPS_NONNULL CanvasSurfaceConst(const Canvas& canvas);
int CanvasWidth(const Canvas& canvas);
int CanvasHeight(const Canvas& canvas);
void CanvasSetWidth(Canvas& canvas, int width);
void CanvasSetHeight(Canvas& canvas, int height);
const char* QPS_NONNULL CanvasGetAttribute(const Canvas& canvas,
                                           const char* QPS_NULLABLE attr);
bool CanvasHasAttribute(const Canvas& canvas, const char* QPS_NULLABLE attr);
bool CanvasWrite(const Canvas& canvas, const char* QPS_NULLABLE path);
QPS_NODISCARD Status CanvasToDataUrl(const Canvas& canvas,
                                     const char* QPS_NULLABLE type,
                                     DataUrl& out_url);
void CanvasSetOnDraw(Canvas& canvas, OnDrawFn QPS_NULLABLE fn,
                     void* QPS_NULLABLE user_data);
void CanvasInvokeOnDraw(Canvas& canvas);

// --- Context2D ---
void ContextDestroy(Context* QPS_NULLABLE ctx);

class OwnedContext {
  Context* QPS_NULLABLE ptr_;

 public:
  OwnedContext() : ptr_(nullptr) {}
  explicit OwnedContext(Context* QPS_NULLABLE p) : ptr_(p) {}
  ~OwnedContext() {
    if (ptr_ != nullptr) {
      ContextDestroy(ptr_);
    }
  }
  OwnedContext(const OwnedContext&) = delete;
  OwnedContext& operator=(const OwnedContext&) = delete;

  Context* QPS_NULLABLE get() const { return ptr_; }
  bool ok() const { return ptr_ != nullptr; }
  Context& operator*() const { return *ptr_; }
  Context* QPS_NULLABLE operator->() const { return ptr_; }

  Context* QPS_NULLABLE release() {
    Context* out = ptr_;
    ptr_ = nullptr;
    return out;
  }

  void reset(Context* QPS_NULLABLE p = nullptr) {
    if (ptr_ != p) {
      if (ptr_ != nullptr) {
        ContextDestroy(ptr_);
      }
      ptr_ = p;
    }
  }

  void swap(OwnedContext& other) {
    Context* tmp = ptr_;
    ptr_ = other.ptr_;
    other.ptr_ = tmp;
  }
};

QPS_NODISCARD Status ContextCreate(Canvas& canvas, OwnedContext& out);

Canvas* QPS_NULLABLE ContextCanvas(const Context& ctx);
void ContextDetachCanvas(Context& ctx);
void ContextRebind(Context& ctx);
BLContextCore* QPS_NONNULL ContextBl(Context& ctx);

bool ContextSave(Context& ctx);
void ContextRestore(Context& ctx);
void ContextScale(Context& ctx, double x, double y);
void ContextRotate(Context& ctx, double angle);
void ContextTranslate(Context& ctx, double x, double y);
void ContextTransform(Context& ctx, double a, double b, double c, double d,
                      double e, double f);
void ContextSetTransform(Context& ctx, double a, double b, double c, double d,
                         double e, double f);

void ContextCreateLinearGradient(Context& ctx, double x0, double y0, double x1,
                                 double y1, Style& out_style);
void ContextCreateRadialGradient(Context& ctx, double x0, double y0, double r0,
                                 double x1, double y1, double r1,
                                 Style& out_style);
void ContextCreatePattern(Context& ctx, const Canvas& image,
                          const char* QPS_NULLABLE repetition,
                          Style& out_style);

void ContextClearRect(Context& ctx, double x, double y, double w, double h);
void ContextFillRect(Context& ctx, double x, double y, double w, double h);
void ContextStrokeRect(Context& ctx, double x, double y, double w, double h);

void ContextBeginPath(Context& ctx);
void ContextClosePath(Context& ctx);
void ContextMoveTo(Context& ctx, double x, double y);
void ContextLineTo(Context& ctx, double x, double y);
void ContextQuadraticCurveTo(Context& ctx, double cpx, double cpy, double x,
                             double y);
void ContextBezierCurveTo(Context& ctx, double cp1x, double cp1y, double cp2x,
                          double cp2y, double x, double y);
// Returns false if radius < 0 (caller should throw).
bool ContextArcTo(Context& ctx, double x1, double y1, double x2, double y2,
                  double radius);
void ContextRect(Context& ctx, double x, double y, double w, double h);
// Returns false if radius < 0 (caller should throw).
bool ContextArc(Context& ctx, double x, double y, double radius,
                double start_angle, double end_angle, bool anticlockwise);

void ContextFill(Context& ctx, const char* QPS_NULLABLE fill_rule);
void ContextStroke(Context& ctx);
void ContextClip(Context& ctx, const char* QPS_NULLABLE fill_rule);
bool ContextIsPointInPath(Context& ctx, double x, double y,
                          const char* QPS_NULLABLE fill_rule);

void ContextFillText(Context& ctx, const char* QPS_NULLABLE text, double x,
                     double y, bool has_max_width, double max_width);
void ContextStrokeText(Context& ctx, const char* QPS_NULLABLE text, double x,
                       double y, bool has_max_width, double max_width);
TextMetrics ContextMeasureText(Context& ctx, const char* QPS_NULLABLE text);

void ContextDrawImageXy(Context& ctx, const BLImageCore& image, double dx,
                        double dy);
void ContextDrawImageRect(Context& ctx, const BLImageCore& image,
                          const BLRect& dst);
void ContextDrawImageSub(Context& ctx, const BLImageCore& image,
                         const BLRect& dst, const BLRectI& src);

QPS_NODISCARD Status ContextGetImageData(Context& ctx, int sx, int sy, int sw,
                                         int sh, PixelBuf& out_pixels);
void ContextPutImageData(Context& ctx, const ImageData& data, int dx, int dy,
                         const BLRectI& dirty_rect);

bool ContextGetImageSmoothingEnabled(const Context& ctx);
void ContextSetImageSmoothingEnabled(Context& ctx, bool enabled);

void ContextSetLineDash(Context& ctx, const double* QPS_NULLABLE segments,
                        size_t count);
QPS_NODISCARD Status ContextGetLineDash(const Context& ctx,
                                        LineDashBuf& out_segs);
double ContextGetLineDashOffset(const Context& ctx);
void ContextSetLineDashOffset(Context& ctx, double offset);

double ContextGetLineWidth(const Context& ctx);
void ContextSetLineWidth(Context& ctx, double width);
const char* QPS_NONNULL ContextGetLineCap(const Context& ctx);
void ContextSetLineCap(Context& ctx, const char* QPS_NULLABLE cap);
const char* QPS_NONNULL ContextGetLineJoin(const Context& ctx);
void ContextSetLineJoin(Context& ctx, const char* QPS_NULLABLE join);
double ContextGetMiterLimit(const Context& ctx);
void ContextSetMiterLimit(Context& ctx, double limit);
double ContextGetGlobalAlpha(const Context& ctx);
void ContextSetGlobalAlpha(Context& ctx, double alpha);
const char* QPS_NONNULL ContextGetGlobalCompositeOperation(const Context& ctx);
void ContextSetGlobalCompositeOperation(Context& ctx,
                                        const char* QPS_NULLABLE op);

const char* QPS_NONNULL ContextGetFont(const Context& ctx);
void ContextSetFont(Context& ctx, const char* QPS_NULLABLE font);
const char* QPS_NONNULL ContextGetTextAlign(const Context& ctx);
void ContextSetTextAlign(Context& ctx, const char* QPS_NULLABLE align);
const char* QPS_NONNULL ContextGetTextBaseline(const Context& ctx);
void ContextSetTextBaseline(Context& ctx, const char* QPS_NULLABLE baseline);
const char* QPS_NONNULL ContextGetDirection(const Context& ctx);
void ContextSetDirection(Context& ctx, const char* QPS_NULLABLE dir);
const char* QPS_NONNULL ContextGetLetterSpacing(const Context& ctx);
void ContextSetLetterSpacing(Context& ctx, const char* QPS_NULLABLE spacing);

void ContextGetFillStyle(const Context& ctx, Style& out_style);
void ContextSetFillStyle(Context& ctx, const Style& style);
void ContextSetFillColor(Context& ctx, qps::Color color);
void ContextGetStrokeStyle(const Context& ctx, Style& out_style);
void ContextSetStrokeStyle(Context& ctx, const Style& style);
void ContextSetStrokeColor(Context& ctx, qps::Color color);

}  // namespace qps

#endif  // QUICKPS_CANVAS_CONTEXT_H_
