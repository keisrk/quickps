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

class Canvas;
class Context;
class OwnedCanvas;
class OwnedContext;
class DataUrl;

struct ContextTextState {
  char font_str[256];
  qps::ParsedFontSpec font_spec;
  BLFontCore font;
  bool font_valid;
  char text_align[16];
  char text_baseline[16];
  char direction[16];
  char letter_spacing_str[64];
  double letter_spacing_px;
};

struct ContextClipEntry;
struct ContextFontCacheEntry;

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
class Canvas {
  friend class Context;

  int width_;
  int height_;
  BLImageCore surface_;
  Context* QPS_NULLABLE active_context_;
  OnDrawFn QPS_NULLABLE on_draw_;
  void* QPS_NULLABLE on_draw_user_data_;

  void Resize();

 public:
  QPS_NODISCARD static Status Create(int width, int height, OwnedCanvas& out);
  static void Destroy(Canvas* QPS_NULLABLE canvas);

  BLImageCore* QPS_NONNULL surface();
  const BLImageCore* QPS_NONNULL surface_const() const;
  int width() const;
  int height() const;
  void SetWidth(int width);
  void SetHeight(int height);
  const char* QPS_NONNULL GetAttribute(const char* QPS_NULLABLE attr) const;
  bool HasAttribute(const char* QPS_NULLABLE attr) const;
  bool Write(const char* QPS_NULLABLE path) const;
  QPS_NODISCARD Status ToDataUrl(const char* QPS_NULLABLE type,
                                 DataUrl& out_url) const;
  void SetOnDraw(OnDrawFn QPS_NULLABLE fn, void* QPS_NULLABLE user_data);
  void InvokeOnDraw();
};

class OwnedCanvas {
  Canvas* QPS_NULLABLE ptr_;

 public:
  OwnedCanvas() : ptr_(nullptr) {}
  explicit OwnedCanvas(Canvas* QPS_NULLABLE p) : ptr_(p) {}
  ~OwnedCanvas() {
    if (ptr_ != nullptr) {
      Canvas::Destroy(ptr_);
    }
  }
  OwnedCanvas(const OwnedCanvas&) = delete;
  OwnedCanvas& operator=(const OwnedCanvas&) = delete;

  bool ok() const { return ptr_ != nullptr; }
  Canvas& value() { return *ptr_; }
  const Canvas& value() const { return *ptr_; }

  Canvas* QPS_NULLABLE release() {
    Canvas* out = ptr_;
    ptr_ = nullptr;
    return out;
  }

  void reset(Canvas* QPS_NULLABLE p = nullptr) {
    if (ptr_ != p) {
      if (ptr_ != nullptr) {
        Canvas::Destroy(ptr_);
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

  char* QPS_NULLABLE data() const { return ptr_; }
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

// --- Context2D ---
class Context {
  using DrawOpFn = void (*)(BLContextCore* QPS_NONNULL bl_ctx,
                            void* QPS_NULLABLE user_data);

  Canvas* QPS_NULLABLE canvas_;
  BLContextCore context_;
  BLPathCore path_;

  bool has_clip_mask_;
  BLImageCore clip_mask_;
  ContextClipEntry* QPS_NULLABLE clip_stack_;
  size_t clip_stack_len_;
  size_t clip_stack_cap_;

  ContextTextState text_state_;
  ContextTextState* QPS_NULLABLE text_stack_;
  size_t text_stack_len_;
  size_t text_stack_cap_;

  ContextFontCacheEntry* QPS_NULLABLE font_cache_;
  size_t font_cache_len_;
  size_t font_cache_cap_;

  bool image_smoothing_enabled_;

  void ClearStacks();
  void DrawWithClipMask(DrawOpFn QPS_NONNULL fn, void* QPS_NULLABLE user_data);
  ContextFontCacheEntry* QPS_NULLABLE
  FontCacheFind(const char* QPS_NONNULL key);
  void FontCachePut(const char* QPS_NONNULL key,
                    const qps::ParsedFontSpec* QPS_NONNULL spec,
                    const BLFontCore* QPS_NONNULL font);
  const BLFontCore* QPS_NONNULL EnsureFontResolved();
  void RenderText(const char* QPS_NULLABLE text, double x, double y,
                  bool has_max_width, double max_width, bool is_stroke);

 public:
  QPS_NODISCARD static Status Create(Canvas& canvas, OwnedContext& out);
  static void Destroy(Context* QPS_NULLABLE ctx);

  Canvas* QPS_NULLABLE canvas() const;
  void DetachCanvas();
  void Rebind();
  BLContextCore* QPS_NONNULL bl();

  bool Save();
  void Restore();
  void Scale(double x, double y);
  void Rotate(double angle);
  void Translate(double x, double y);
  void Transform(double a, double b, double c, double d, double e, double f);
  void SetTransform(double a, double b, double c, double d, double e, double f);

  void CreateLinearGradient(double x0, double y0, double x1, double y1,
                            Style& out_style);
  void CreateRadialGradient(double x0, double y0, double r0, double x1,
                            double y1, double r1, Style& out_style);
  void CreatePattern(const Canvas& image, const char* QPS_NULLABLE repetition,
                     Style& out_style);

  void ClearRect(double x, double y, double w, double h);
  void FillRect(double x, double y, double w, double h);
  void StrokeRect(double x, double y, double w, double h);

  void BeginPath();
  void ClosePath();
  void MoveTo(double x, double y);
  void LineTo(double x, double y);
  void QuadraticCurveTo(double cpx, double cpy, double x, double y);
  void BezierCurveTo(double cp1x, double cp1y, double cp2x, double cp2y,
                     double x, double y);
  // Returns false if radius < 0 (caller should throw).
  bool ArcTo(double x1, double y1, double x2, double y2, double radius);
  void Rect(double x, double y, double w, double h);
  // Returns false if radius < 0 (caller should throw).
  bool Arc(double x, double y, double radius, double start_angle,
           double end_angle, bool anticlockwise);

  void Fill(const char* QPS_NULLABLE fill_rule);
  void Stroke();
  void Clip(const char* QPS_NULLABLE fill_rule);
  bool IsPointInPath(double x, double y, const char* QPS_NULLABLE fill_rule);

  void FillText(const char* QPS_NULLABLE text, double x, double y,
                bool has_max_width, double max_width);
  void StrokeText(const char* QPS_NULLABLE text, double x, double y,
                  bool has_max_width, double max_width);
  TextMetrics MeasureText(const char* QPS_NULLABLE text);

  void DrawImageXy(const BLImageCore& image, double dx, double dy);
  void DrawImageRect(const BLImageCore& image, const BLRect& dst);
  void DrawImageSub(const BLImageCore& image, const BLRect& dst,
                    const BLRectI& src);

  QPS_NODISCARD Status GetImageData(int sx, int sy, int sw, int sh,
                                    PixelBuf& out_pixels);
  void PutImageData(const ImageData& data, int dx, int dy,
                    const BLRectI& dirty_rect);

  bool image_smoothing_enabled() const;
  void SetImageSmoothingEnabled(bool enabled);

  void SetLineDash(const double* QPS_NULLABLE segments, size_t count);
  QPS_NODISCARD Status GetLineDash(LineDashBuf& out_segs) const;
  double line_dash_offset() const;
  void SetLineDashOffset(double offset);

  double line_width() const;
  void SetLineWidth(double width);
  const char* QPS_NONNULL line_cap() const;
  void SetLineCap(const char* QPS_NULLABLE cap);
  const char* QPS_NONNULL line_join() const;
  void SetLineJoin(const char* QPS_NULLABLE join);
  double miter_limit() const;
  void SetMiterLimit(double limit);
  double global_alpha() const;
  void SetGlobalAlpha(double alpha);
  const char* QPS_NONNULL global_composite_operation() const;
  void SetGlobalCompositeOperation(const char* QPS_NULLABLE op);

  const char* QPS_NONNULL font() const;
  void SetFont(const char* QPS_NULLABLE font);
  const char* QPS_NONNULL text_align() const;
  void SetTextAlign(const char* QPS_NULLABLE align);
  const char* QPS_NONNULL text_baseline() const;
  void SetTextBaseline(const char* QPS_NULLABLE baseline);
  const char* QPS_NONNULL direction() const;
  void SetDirection(const char* QPS_NULLABLE dir);
  const char* QPS_NONNULL letter_spacing() const;
  void SetLetterSpacing(const char* QPS_NULLABLE spacing);

  void GetFillStyle(Style& out_style) const;
  void SetFillStyle(const Style& style);
  void SetFillColor(qps::Color color);
  void GetStrokeStyle(Style& out_style) const;
  void SetStrokeStyle(const Style& style);
  void SetStrokeColor(qps::Color color);
};

class OwnedContext {
  Context* QPS_NULLABLE ptr_;

 public:
  OwnedContext() : ptr_(nullptr) {}
  explicit OwnedContext(Context* QPS_NULLABLE p) : ptr_(p) {}
  ~OwnedContext() {
    if (ptr_ != nullptr) {
      Context::Destroy(ptr_);
    }
  }
  OwnedContext(const OwnedContext&) = delete;
  OwnedContext& operator=(const OwnedContext&) = delete;

  bool ok() const { return ptr_ != nullptr; }
  Context& value() { return *ptr_; }
  const Context& value() const { return *ptr_; }

  Context* QPS_NULLABLE release() {
    Context* out = ptr_;
    ptr_ = nullptr;
    return out;
  }

  void reset(Context* QPS_NULLABLE p = nullptr) {
    if (ptr_ != p) {
      if (ptr_ != nullptr) {
        Context::Destroy(ptr_);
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

}  // namespace qps

#endif  // QUICKPS_CANVAS_CONTEXT_H_
