#include "libquickps/canvas/context.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "libquickps/canvas/base64.h"
#include "libquickps/canvas/bl.h"
#include "libquickps/canvas/context_ops.h"

#define QPS_PI 3.14159265358979323846
#define QPS_TWO_PI (2.0 * QPS_PI)

namespace qps {

struct ContextClipEntry {
  bool has_mask;
  BLImageCore mask;
};

struct ContextFontCacheEntry {
  char* key;
  qps::ParsedFontSpec spec;
  BLFontCore font;
};

bool bl_image_is_empty(const BLImageCore* img) {
  BLImageData data;
  if (bl_image_get_data(img, &data) != BL_SUCCESS) {
    return true;
  }
  return data.size.w <= 0 || data.size.h <= 0;
}

void text_state_init(ContextTextState* ts) {
  memset(ts, 0, sizeof(*ts));
  memcpy(ts->font_str, "10px sans-serif", sizeof("10px sans-serif"));
  qps::InitDefaultFontSpec(ts->font_spec);
  bl_font_init(&ts->font);
  ts->font_valid = false;
  memcpy(ts->text_align, "start", sizeof("start"));
  memcpy(ts->text_baseline, "alphabetic", sizeof("alphabetic"));
  memcpy(ts->direction, "ltr", sizeof("ltr"));
  memcpy(ts->letter_spacing_str, "0px", sizeof("0px"));
  ts->letter_spacing_px = 0.0;
}

void text_state_copy(ContextTextState* dst, const ContextTextState* src) {
  memcpy(dst->font_str, src->font_str, sizeof(dst->font_str));
  dst->font_spec = src->font_spec;
  bl_font_assign_weak(&dst->font, &src->font);
  dst->font_valid = src->font_valid;
  memcpy(dst->text_align, src->text_align, sizeof(dst->text_align));
  memcpy(dst->text_baseline, src->text_baseline, sizeof(dst->text_baseline));
  memcpy(dst->direction, src->direction, sizeof(dst->direction));
  memcpy(dst->letter_spacing_str, src->letter_spacing_str,
         sizeof(dst->letter_spacing_str));
  dst->letter_spacing_px = src->letter_spacing_px;
}

void text_state_destroy(ContextTextState* ts) {
  bl_font_destroy(&ts->font);
  ts->font_valid = false;
}

BLFillRule parse_fill_rule(const char* fill_rule) {
  if (fill_rule != nullptr && strcmp(fill_rule, "evenodd") == 0) {
    return BL_FILL_RULE_EVEN_ODD;
  }
  return BL_FILL_RULE_NON_ZERO;
}

BLExtendMode parse_extend_mode(const char* repetition) {
  if (repetition == nullptr) {
    return BL_EXTEND_MODE_REPEAT;
  }
  if (strcmp(repetition, "no-repeat") == 0) {
    return BL_EXTEND_MODE_PAD;
  }
  if (strcmp(repetition, "repeat-x") == 0) {
    return BL_EXTEND_MODE_REPEAT_X_PAD_Y;
  }
  if (strcmp(repetition, "repeat-y") == 0) {
    return BL_EXTEND_MODE_PAD_X_REPEAT_Y;
  }
  return BL_EXTEND_MODE_REPEAT;
}

void Context::ClearStacks() {
  for (size_t i = 0; i < clip_stack_len_; i++) {
    if (clip_stack_[i].has_mask) {
      bl_image_destroy(&clip_stack_[i].mask);
    }
  }
  clip_stack_len_ = 0;

  for (size_t i = 0; i < text_stack_len_; i++) {
    text_state_destroy(&text_stack_[i]);
  }
  text_stack_len_ = 0;

  if (has_clip_mask_) {
    bl_image_destroy(&clip_mask_);
    has_clip_mask_ = false;
  }
}

void Context::DrawWithClipMask(DrawOpFn fn, void* user_data) {
  if (!has_clip_mask_) {
    fn(&context_, user_data);
    return;
  }

  BLSize target_size = {0.0, 0.0};
  bl_context_get_target_size(&context_, &target_size);
  int w = static_cast<int>(target_size.w);
  int h = static_cast<int>(target_size.h);
  if (w <= 0 || h <= 0) {
    return;
  }

  qps::BlImage layer(w, h, BL_FORMAT_PRGB32);

  {
    qps::BlContext layer_ctx(layer.raw(), nullptr);
    bl_context_clear_all(layer_ctx.raw());

    BLContextHints hints;
    bl_context_get_hints(&context_, &hints);
    bl_context_set_hints(layer_ctx.raw(), &hints);
    bl_context_set_global_alpha(layer_ctx.raw(),
                                bl_context_get_global_alpha(&context_));
    bl_context_set_fill_rule(layer_ctx.raw(),
                             bl_context_get_fill_rule(&context_));

    {
      qps::BlStrokeOptions stroke_opts;
      bl_context_get_stroke_options(&context_, stroke_opts.raw());
      bl_context_set_stroke_options(layer_ctx.raw(), stroke_opts.raw());
    }

    {
      qps::BlVar fill_style;
      bl_context_get_fill_style(&context_, fill_style.raw());
      bl_context_set_fill_style(layer_ctx.raw(), fill_style.raw());
    }
    bl_context_set_fill_alpha(layer_ctx.raw(),
                              bl_context_get_fill_alpha(&context_));

    {
      qps::BlVar stroke_style;
      bl_context_get_stroke_style(&context_, stroke_style.raw());
      bl_context_set_stroke_style(layer_ctx.raw(), stroke_style.raw());
    }
    bl_context_set_stroke_alpha(layer_ctx.raw(),
                                bl_context_get_stroke_alpha(&context_));

    BLMatrix2D user_tx;
    bl_context_get_user_transform(&context_, &user_tx);
    bl_context_apply_transform_op(layer_ctx.raw(), BL_TRANSFORM_OP_ASSIGN,
                                  &user_tx);

    fn(layer_ctx.raw(), user_data);

    bl_context_apply_transform_op(layer_ctx.raw(), BL_TRANSFORM_OP_RESET,
                                  nullptr);
    bl_context_set_comp_op(layer_ctx.raw(), BL_COMP_OP_DST_IN);
    BLPointI zero = {0, 0};
    bl_context_blit_image_i(layer_ctx.raw(), &zero, &clip_mask_, nullptr);
  }

  BLPointI zero = {0, 0};
  bl_context_save(&context_, nullptr);
  bl_context_apply_transform_op(&context_, BL_TRANSFORM_OP_RESET, nullptr);
  bl_context_set_global_alpha(&context_, 1.0);
  bl_context_blit_image_i(&context_, &zero, layer.raw(), nullptr);
  bl_context_restore(&context_, nullptr);
}

/* --- Canvas implementation --- */
Status Canvas::Create(int width, int height, OwnedCanvas& out) {
  out.reset();
  if (width > kMaxCanvasDim || height > kMaxCanvasDim) {
    return kErrInvalidArg;
  }
  OwnedCanvas canvas(static_cast<Canvas*>(calloc(1, sizeof(Canvas))));
  if (!canvas.ok()) {
    return kErrOom;
  }
  Canvas& ref = canvas.value();
  ref.width_ = width;
  ref.height_ = height;
  bl_image_init(&ref.surface_);
  if (width > 0 && height > 0) {
    if (bl_image_create(&ref.surface_, width, height, BL_FORMAT_PRGB32) !=
        BL_SUCCESS) {
      return kErrOom;
    }
    qps::BlContext tmp(&ref.surface_, nullptr);
    bl_context_clear_all(tmp.raw());
  }
  out.swap(canvas);
  return kOk;
}

void Canvas::Destroy(Canvas* canvas) {
  if (canvas == nullptr) {
    return;
  }
  if (canvas->active_context_ != nullptr) {
    canvas->active_context_->DetachCanvas();
    canvas->active_context_ = nullptr;
  }
  bl_image_destroy(&canvas->surface_);
  free(canvas);
}

BLImageCore* Canvas::surface() { return &surface_; }

const BLImageCore* Canvas::surface_const() const { return &surface_; }

int Canvas::width() const { return width_; }

int Canvas::height() const { return height_; }

void Canvas::Resize() {
  if (width_ > 0 && height_ > 0) {
    bl_image_create(&surface_, width_, height_, BL_FORMAT_PRGB32);
    qps::BlContext tmp(&surface_, nullptr);
    bl_context_clear_all(tmp.raw());
  } else {
    bl_image_reset(&surface_);
  }
  if (active_context_ != nullptr) {
    active_context_->Rebind();
  }
}

void Canvas::SetWidth(int width) {
  if (width_ == width) {
    return;
  }
  width_ = width < 0 ? 0 : width;
  Resize();
}

void Canvas::SetHeight(int height) {
  if (height_ == height) {
    return;
  }
  height_ = height < 0 ? 0 : height;
  Resize();
}

const char* Canvas::GetAttribute(const char* attr) const {
  (void)attr;
  return "nope";
}

bool Canvas::HasAttribute(const char* attr) const {
  (void)attr;
  return false;
}

bool Canvas::Write(const char* path) const {
  if (path == nullptr) {
    return false;
  }
  return bl_image_write_to_file(&surface_, path, nullptr) == BL_SUCCESS;
}

Status Canvas::ToDataUrl(const char* type, DataUrl& out_url) const {
  out_url.reset();
  if (bl_image_is_empty(&surface_)) {
    out_url.reset(strdup("data:image/png;base64,"));
    return out_url.ok() ? kOk : kErrOom;
  }
  const char* codec_name = "PNG";
  const char* mime = "image/png";
  if (type != nullptr) {
    if (strcmp(type, "image/jpeg") == 0 || strcmp(type, "image/jpg") == 0) {
      codec_name = "JPEG";
      mime = "image/jpeg";
    } else if (strcmp(type, "image/bmp") == 0) {
      codec_name = "BMP";
      mime = "image/bmp";
    }
  }

  qps::BlImageCodec codec;
  if (bl_image_codec_find_by_name(codec.raw(), codec_name, strlen(codec_name),
                                  nullptr) != BL_SUCCESS) {
    bl_image_codec_find_by_name(codec.raw(), "PNG", 3, nullptr);
    mime = "image/png";
  }

  qps::BlArray buffer(BL_OBJECT_TYPE_ARRAY_UINT8);
  if (bl_image_write_to_data(&surface_, buffer.raw(), codec.raw()) !=
      BL_SUCCESS) {
    out_url.reset(strdup(""));
    return out_url.ok() ? kOk : kErrOom;
  }

  const uint8_t* raw =
      static_cast<const uint8_t*>(bl_array_get_data(buffer.raw()));
  size_t raw_size = bl_array_get_size(buffer.raw());
  qps::Base64Text b64;
  if (qps::Base64Encode(raw, raw_size, b64) != qps::kOk) {
    out_url.reset(strdup(""));
    return out_url.ok() ? kOk : kErrOom;
  }

  size_t total =
      strlen("data:") + strlen(mime) + strlen(";base64,") + b64.size() + 1u;
  DataUrl out(static_cast<char*>(malloc(total)));
  if (!out.ok()) {
    return kErrOom;
  }
  snprintf(out.data(), total, "data:%s;base64,%s", mime, b64.c_str());
  out_url.swap(out);
  return kOk;
}

void Canvas::SetOnDraw(OnDrawFn fn, void* user_data) {
  on_draw_ = fn;
  on_draw_user_data_ = user_data;
}

void Canvas::InvokeOnDraw() {
  if (on_draw_ != nullptr) {
    on_draw_(*this, on_draw_user_data_);
  }
}

/* --- Context2D implementation --- */

Status Context::Create(Canvas& canvas, OwnedContext& out) {
  out.reset();
  OwnedContext ctx(static_cast<Context*>(calloc(1, sizeof(Context))));
  if (!ctx.ok()) {
    return kErrOom;
  }
  Context& ref = ctx.value();
  ref.canvas_ = &canvas;
  bl_context_init(&ref.context_);
  bl_path_init(&ref.path_);
  text_state_init(&ref.text_state_);
  ref.image_smoothing_enabled_ = true;

  if (!bl_image_is_empty(&canvas.surface_)) {
    bl_context_begin(&ref.context_, &canvas.surface_, nullptr);
    BLRgba black = {0.0f, 0.0f, 0.0f, 1.0f};
    bl_context_set_fill_style_rgba(&ref.context_, &black);
    bl_context_set_stroke_style_rgba(&ref.context_, &black);
  }
  canvas.active_context_ = &ref;
  out.swap(ctx);
  return kOk;
}

void Context::Destroy(Context* ctx) {
  if (ctx == nullptr) {
    return;
  }
  if (ctx->canvas_ != nullptr) {
    if (ctx->canvas_->active_context_ == ctx) {
      ctx->canvas_->active_context_ = nullptr;
    }
    ctx->canvas_ = nullptr;
  }
  ctx->ClearStacks();
  free(ctx->clip_stack_);
  free(ctx->text_stack_);

  for (size_t i = 0; i < ctx->font_cache_len_; i++) {
    free(ctx->font_cache_[i].key);
    bl_font_destroy(&ctx->font_cache_[i].font);
  }
  free(ctx->font_cache_);

  text_state_destroy(&ctx->text_state_);
  bl_path_destroy(&ctx->path_);
  /* Work around Blend2D rastercontext.cpp forgetting .dcast() on stroke_options
   * dtor. */
  ctx->SetLineDash(nullptr, 0);
  bl_context_end(&ctx->context_);
  bl_context_destroy(&ctx->context_);
  free(ctx);
}

Canvas* Context::canvas() const { return canvas_; }

void Context::DetachCanvas() { canvas_ = nullptr; }

void Context::Rebind() {
  bl_context_end(&context_);
  if (canvas_ != nullptr && !bl_image_is_empty(&canvas_->surface_)) {
    bl_context_begin(&context_, &canvas_->surface_, nullptr);
    BLRgba black = {0.0f, 0.0f, 0.0f, 1.0f};
    bl_context_set_fill_style_rgba(&context_, &black);
    bl_context_set_stroke_style_rgba(&context_, &black);
  }
  bl_path_clear(&path_);
  ClearStacks();
  text_state_destroy(&text_state_);
  text_state_init(&text_state_);
}

BLContextCore* Context::bl() { return &context_; }

bool Context::Save() {
  if (clip_stack_len_ >= kMaxSaveDepth) {
    return false;
  }
  if (clip_stack_len_ == clip_stack_cap_) {
    size_t new_cap = clip_stack_cap_ == 0 ? 16u : clip_stack_cap_ * 2u;
    if (new_cap > kMaxSaveDepth) {
      new_cap = kMaxSaveDepth;
    }
    ContextClipEntry* new_clip = static_cast<ContextClipEntry*>(
        realloc(clip_stack_, new_cap * sizeof(ContextClipEntry)));
    if (new_clip == nullptr) {
      return false;
    }
    clip_stack_ = new_clip;
    clip_stack_cap_ = new_cap;
  }
  if (text_stack_len_ == text_stack_cap_) {
    size_t new_cap = text_stack_cap_ == 0 ? 16u : text_stack_cap_ * 2u;
    if (new_cap > kMaxSaveDepth) {
      new_cap = kMaxSaveDepth;
    }
    ContextTextState* new_text = static_cast<ContextTextState*>(
        realloc(text_stack_, new_cap * sizeof(ContextTextState)));
    if (new_text == nullptr) {
      return false;
    }
    text_stack_ = new_text;
    text_stack_cap_ = new_cap;
  }

  ContextClipEntry* ce = &clip_stack_[clip_stack_len_++];
  ce->has_mask = has_clip_mask_;
  if (has_clip_mask_) {
    bl_image_init_weak(&ce->mask, &clip_mask_);
  }

  ContextTextState* ts = &text_stack_[text_stack_len_++];
  bl_font_init(&ts->font);
  text_state_copy(ts, &text_state_);

  bl_context_save(&context_, nullptr);
  return true;
}

void Context::Restore() {
  if (clip_stack_len_ > 0) {
    ContextClipEntry* ce = &clip_stack_[--clip_stack_len_];
    if (has_clip_mask_) {
      bl_image_destroy(&clip_mask_);
      has_clip_mask_ = false;
    }
    if (ce->has_mask) {
      bl_image_init_move(&clip_mask_, &ce->mask);
      has_clip_mask_ = true;
    }
  }
  if (text_stack_len_ > 0) {
    ContextTextState* ts = &text_stack_[--text_stack_len_];
    text_state_copy(&text_state_, ts);
    text_state_destroy(ts);
  }
  bl_context_restore(&context_, nullptr);
}

void Context::Scale(double x, double y) {
  double params[2] = {x, y};
  bl_context_apply_transform_op(&context_, BL_TRANSFORM_OP_SCALE, params);
}

void Context::Rotate(double angle) {
  bl_context_apply_transform_op(&context_, BL_TRANSFORM_OP_ROTATE, &angle);
}

void Context::Translate(double x, double y) {
  double params[2] = {x, y};
  bl_context_apply_transform_op(&context_, BL_TRANSFORM_OP_TRANSLATE, params);
}

void Context::Transform(double a, double b, double c, double d, double e,
                        double f) {
  BLMatrix2D m(a, b, c, d, e, f);
  bl_context_apply_transform_op(&context_, BL_TRANSFORM_OP_TRANSFORM, &m);
}

void Context::SetTransform(double a, double b, double c, double d, double e,
                           double f) {
  BLMatrix2D m(a, b, c, d, e, f);
  bl_context_apply_transform_op(&context_, BL_TRANSFORM_OP_ASSIGN, &m);
}

void Context::CreateLinearGradient(double x0, double y0, double x1, double y1,
                                   Style& out_style) {
  BLLinearGradientValues vals = {x0, y0, x1, y1};
  BLGradientCore grad;
  bl_gradient_init_as(&grad, BL_GRADIENT_TYPE_LINEAR, &vals, BL_EXTEND_MODE_PAD,
                      nullptr, 0, nullptr);
  out_style.InitGradient(grad);
  bl_gradient_destroy(&grad);
}

void Context::CreateRadialGradient(double x0, double y0, double r0, double x1,
                                   double y1, double r1, Style& out_style) {
  BLRadialGradientValues vals = {x1, y1, x0, y0, r1, r0};
  BLGradientCore grad;
  bl_gradient_init_as(&grad, BL_GRADIENT_TYPE_RADIAL, &vals, BL_EXTEND_MODE_PAD,
                      nullptr, 0, nullptr);
  out_style.InitGradient(grad);
  bl_gradient_destroy(&grad);
}

void Context::CreatePattern(const Canvas& image, const char* repetition,
                            Style& out_style) {
  BLPatternCore pat;
  bl_pattern_init_as(&pat, &image.surface_, nullptr,
                     parse_extend_mode(repetition), nullptr);
  out_style.InitPattern(pat);
  bl_pattern_destroy(&pat);
}

void Context::ClearRect(double x, double y, double w, double h) {
  BLRect rect = {x, y, w, h};
  if (!has_clip_mask_) {
    bl_context_clear_rect_d(&context_, &rect);
    return;
  }

  BLSize target_size = {0.0, 0.0};
  bl_context_get_target_size(&context_, &target_size);
  int tw = static_cast<int>(target_size.w);
  int th = static_cast<int>(target_size.h);
  if (tw <= 0 || th <= 0) {
    return;
  }

  BLImageCore layer;
  bl_image_init_as(&layer, tw, th, BL_FORMAT_PRGB32);
  BLContextCore layer_ctx;
  bl_context_init_as(&layer_ctx, &layer, nullptr);
  bl_context_clear_all(&layer_ctx);

  BLMatrix2D user_tx;
  bl_context_get_user_transform(&context_, &user_tx);
  bl_context_apply_transform_op(&layer_ctx, BL_TRANSFORM_OP_ASSIGN, &user_tx);
  bl_context_set_fill_style_rgba32(&layer_ctx, 0xFFFFFFFFu);
  bl_context_fill_rect_d(&layer_ctx, &rect);
  bl_context_apply_transform_op(&layer_ctx, BL_TRANSFORM_OP_RESET, nullptr);
  bl_context_set_comp_op(&layer_ctx, BL_COMP_OP_DST_IN);
  BLPointI zero = {0, 0};
  bl_context_blit_image_i(&layer_ctx, &zero, &clip_mask_, nullptr);
  bl_context_end(&layer_ctx);
  bl_context_destroy(&layer_ctx);

  bl_context_save(&context_, nullptr);
  bl_context_apply_transform_op(&context_, BL_TRANSFORM_OP_RESET, nullptr);
  bl_context_set_comp_op(&context_, BL_COMP_OP_DST_OUT);
  bl_context_blit_image_i(&context_, &zero, &layer, nullptr);
  bl_context_restore(&context_, nullptr);

  bl_image_destroy(&layer);
}
void op_fill_rect(BLContextCore* c, void* ud) {
  bl_context_fill_rect_d(c, static_cast<const BLRect*>(ud));
}

void op_stroke_rect(BLContextCore* c, void* ud) {
  bl_context_stroke_rect_d(c, static_cast<const BLRect*>(ud));
}
void Context::FillRect(double x, double y, double w, double h) {
  if (w == 0.0 || h == 0.0) {
    return;
  }
  BLRect r = {x, y, w, h};
  DrawWithClipMask(op_fill_rect, &r);
}

void Context::StrokeRect(double x, double y, double w, double h) {
  if (w == 0.0 || h == 0.0) {
    return;
  }
  BLRect r = {x, y, w, h};
  DrawWithClipMask(op_stroke_rect, &r);
}

void Context::BeginPath() { bl_path_clear(&path_); }

void Context::ClosePath() { bl_path_close(&path_); }

void Context::MoveTo(double x, double y) { bl_path_move_to(&path_, x, y); }

void Context::LineTo(double x, double y) { bl_path_line_to(&path_, x, y); }

void Context::QuadraticCurveTo(double cpx, double cpy, double x, double y) {
  bl_path_quad_to(&path_, cpx, cpy, x, y);
}

void Context::BezierCurveTo(double cp1x, double cp1y, double cp2x, double cp2y,
                            double x, double y) {
  bl_path_cubic_to(&path_, cp1x, cp1y, cp2x, cp2y, x, y);
}

bool Context::ArcTo(double x1, double y1, double x2, double y2, double radius) {
  if (!isfinite(x1) || !isfinite(y1) || !isfinite(x2) || !isfinite(y2) ||
      !isfinite(radius)) {
    return true;
  }
  if (radius < 0.0) {
    return false;
  }

  BLPoint p0;
  if (bl_path_get_last_vertex(&path_, &p0) != BL_SUCCESS) {
    bl_path_move_to(&path_, x1, y1);
    return true;
  }

  double dx0 = p0.x - x1;
  double dy0 = p0.y - y1;
  double len0 = hypot(dx0, dy0);

  double dx1 = x2 - x1;
  double dy1 = y2 - y1;
  double len1 = hypot(dx1, dy1);

  if (len0 < 1e-9 || len1 < 1e-9 || radius == 0.0) {
    bl_path_line_to(&path_, x1, y1);
    return true;
  }

  double ux0 = dx0 / len0;
  double uy0 = dy0 / len0;
  double ux1 = dx1 / len1;
  double uy1 = dy1 / len1;

  double cross = ux0 * uy1 - uy0 * ux1;
  if (fabs(cross) < 1e-9) {
    bl_path_line_to(&path_, x1, y1);
    return true;
  }

  double dot = ux0 * ux1 + uy0 * uy1;
  if (dot < -1.0) dot = -1.0;
  if (dot > 1.0) dot = 1.0;
  double half_angle = 0.5 * acos(dot);
  double tan_half = tan(half_angle);
  if (fabs(tan_half) < 1e-9) {
    bl_path_line_to(&path_, x1, y1);
    return true;
  }

  double dist = radius / tan_half;
  double t0x = x1 + ux0 * dist;
  double t0y = y1 + uy0 * dist;
  double t1x = x1 + ux1 * dist;
  double t1y = y1 + uy1 * dist;

  double sign = cross < 0.0 ? 1.0 : -1.0;
  double cx = t0x + sign * (-uy0) * radius;
  double cy = t0y + sign * ux0 * radius;

  double start_angle = atan2(t0y - cy, t0x - cx);
  double end_angle = atan2(t1y - cy, t1x - cx);
  double sweep = end_angle - start_angle;
  if (cross < 0.0) {
    if (sweep < 0.0) sweep += QPS_TWO_PI;
  } else {
    if (sweep > 0.0) sweep -= QPS_TWO_PI;
  }

  bl_path_arc_to(&path_, cx, cy, radius, radius, start_angle, sweep, false);
  return true;
}

void Context::Rect(double x, double y, double w, double h) {
  BLRect r = {x, y, w, h};
  bl_path_add_rect_d(&path_, &r, BL_GEOMETRY_DIRECTION_CW);
}

bool Context::Arc(double x, double y, double radius, double start_angle,
                  double end_angle, bool anticlockwise) {
  if (!isfinite(x) || !isfinite(y) || !isfinite(radius) ||
      !isfinite(start_angle) || !isfinite(end_angle)) {
    return true;
  }
  if (radius < 0.0) {
    return false;
  }

  double sweep = end_angle - start_angle;
  if (!anticlockwise) {
    if (sweep >= QPS_TWO_PI) {
      sweep = QPS_TWO_PI;
    } else {
      while (sweep < 0.0) {
        sweep += QPS_TWO_PI;
      }
    }
  } else {
    if (sweep <= -QPS_TWO_PI) {
      sweep = -QPS_TWO_PI;
    } else {
      while (sweep > 0.0) {
        sweep -= QPS_TWO_PI;
      }
    }
  }

  bl_path_arc_to(&path_, x, y, radius, radius, start_angle, sweep, false);
  return true;
}
void op_fill_path(BLContextCore* c, void* ud) {
  BLPoint origin = {0.0, 0.0};
  bl_context_fill_path_d(c, &origin, static_cast<const BLPathCore*>(ud));
}

void op_stroke_path(BLContextCore* c, void* ud) {
  BLPoint origin = {0.0, 0.0};
  bl_context_stroke_path_d(c, &origin, static_cast<const BLPathCore*>(ud));
}
void Context::Fill(const char* fill_rule) {
  if (fill_rule != nullptr) {
    bl_context_set_fill_rule(&context_, parse_fill_rule(fill_rule));
  }
  DrawWithClipMask(op_fill_path, &path_);
}

void Context::Stroke() { DrawWithClipMask(op_stroke_path, &path_); }

void Context::Clip(const char* fill_rule) {
  if (fill_rule != nullptr) {
    bl_context_set_fill_rule(&context_, parse_fill_rule(fill_rule));
  }
  BLSize target_size = {0.0, 0.0};
  bl_context_get_target_size(&context_, &target_size);
  int w = static_cast<int>(target_size.w);
  int h = static_cast<int>(target_size.h);
  if (w <= 0 || h <= 0) {
    return;
  }

  BLImageCore new_mask;
  bl_image_init_as(&new_mask, w, h, BL_FORMAT_PRGB32);
  BLContextCore mask_ctx;
  bl_context_init_as(&mask_ctx, &new_mask, nullptr);
  bl_context_clear_all(&mask_ctx);

  BLMatrix2D user_tx;
  bl_context_get_user_transform(&context_, &user_tx);
  bl_context_apply_transform_op(&mask_ctx, BL_TRANSFORM_OP_ASSIGN, &user_tx);
  bl_context_set_fill_rule(&mask_ctx, bl_context_get_fill_rule(&context_));
  bl_context_set_fill_style_rgba32(&mask_ctx, 0xFFFFFFFFu);

  BLPoint origin = {0.0, 0.0};
  bl_context_fill_path_d(&mask_ctx, &origin, &path_);

  if (has_clip_mask_) {
    bl_context_apply_transform_op(&mask_ctx, BL_TRANSFORM_OP_RESET, nullptr);
    bl_context_set_comp_op(&mask_ctx, BL_COMP_OP_DST_IN);
    BLPointI zero = {0, 0};
    bl_context_blit_image_i(&mask_ctx, &zero, &clip_mask_, nullptr);
    bl_image_destroy(&clip_mask_);
  }
  bl_context_end(&mask_ctx);
  bl_context_destroy(&mask_ctx);

  bl_image_init_move(&clip_mask_, &new_mask);
  has_clip_mask_ = true;
}

bool Context::IsPointInPath(double x, double y, const char* fill_rule) {
  if (fill_rule != nullptr) {
    bl_context_set_fill_rule(&context_, parse_fill_rule(fill_rule));
  }
  BLPoint pt = {x, y};
  return bl_path_hit_test(&path_, &pt, bl_context_get_fill_rule(&context_)) ==
         BL_HIT_TEST_IN;
}

/* --- Styles --- */
void var_to_style(BLVarCore* var, Style* out_style) {
  BLObjectType type = bl_var_get_type(var);
  if (type == BL_OBJECT_TYPE_GRADIENT) {
    out_style->InitGradient(*reinterpret_cast<const BLGradientCore*>(var));
    return;
  }
  if (type == BL_OBJECT_TYPE_PATTERN) {
    out_style->InitPattern(*reinterpret_cast<const BLPatternCore*>(var));
    return;
  }
  BLRgba rgba = {0.0f, 0.0f, 0.0f, 1.0f};
  if (bl_var_to_rgba(var, &rgba) == BL_SUCCESS) {
    qps::Color c = {rgba.r, rgba.g, rgba.b, rgba.a};
    out_style->InitColor(c);
    return;
  }
  out_style->InitColor(qps::MakeColor(0x000000FFu));
}
void Context::GetFillStyle(Style& out_style) const {
  BLVarCore var;
  bl_var_init_null(&var);
  bl_context_get_fill_style(&context_, &var);
  var_to_style(&var, &out_style);
  bl_var_destroy(&var);
}

void Context::SetFillStyle(const Style& style) {
  switch (style.kind) {
    case StyleKind::kColor:
      SetFillColor(style.u.color);
      break;
    case StyleKind::kGradient:
      bl_context_set_fill_style(&context_, &style.u.gradient);
      break;
    case StyleKind::kPattern:
      bl_context_set_fill_style(&context_, &style.u.pattern);
      break;
  }
}

void Context::SetFillColor(qps::Color color) {
  BLRgba rgba = {color.r, color.g, color.b, color.a};
  bl_context_set_fill_style_rgba(&context_, &rgba);
}

void Context::GetStrokeStyle(Style& out_style) const {
  BLVarCore var;
  bl_var_init_null(&var);
  bl_context_get_stroke_style(&context_, &var);
  var_to_style(&var, &out_style);
  bl_var_destroy(&var);
}

void Context::SetStrokeStyle(const Style& style) {
  switch (style.kind) {
    case StyleKind::kColor:
      SetStrokeColor(style.u.color);
      break;
    case StyleKind::kGradient:
      bl_context_set_stroke_style(&context_, &style.u.gradient);
      break;
    case StyleKind::kPattern:
      bl_context_set_stroke_style(&context_, &style.u.pattern);
      break;
  }
}

void Context::SetStrokeColor(qps::Color color) {
  BLRgba rgba = {color.r, color.g, color.b, color.a};
  bl_context_set_stroke_style_rgba(&context_, &rgba);
}

/* --- Font cache & text --- */
ContextFontCacheEntry* Context::FontCacheFind(const char* key) {
  for (size_t i = 0; i < font_cache_len_; i++) {
    if (strcmp(font_cache_[i].key, key) == 0) {
      return &font_cache_[i];
    }
  }
  return nullptr;
}

void Context::FontCachePut(const char* key, const qps::ParsedFontSpec* spec,
                           const BLFontCore* font) {
  if (font_cache_len_ == font_cache_cap_) {
    size_t new_cap = font_cache_cap_ == 0 ? 16u : font_cache_cap_ * 2u;
    ContextFontCacheEntry* new_arr = static_cast<ContextFontCacheEntry*>(
        realloc(font_cache_, new_cap * sizeof(ContextFontCacheEntry)));
    if (new_arr == nullptr) {
      return;
    }
    font_cache_ = new_arr;
    font_cache_cap_ = new_cap;
  }
  ContextFontCacheEntry* e = &font_cache_[font_cache_len_++];
  e->key = strdup(key);
  e->spec = *spec;
  bl_font_init_weak(&e->font, font);
}
const BLFontCore* Context::EnsureFontResolved() {
  if (!text_state_.font_valid) {
    ContextFontCacheEntry* cached = FontCacheFind(text_state_.font_str);
    if (cached != nullptr) {
      text_state_.font_spec = cached->spec;
      bl_font_assign_weak(&text_state_.font, &cached->font);
    } else {
      FontRegistry::Get().Resolve(text_state_.font_spec, text_state_.font);
      FontCachePut(text_state_.font_str, &text_state_.font_spec,
                   &text_state_.font);
    }
    text_state_.font_valid = true;
  }
  return &text_state_.font;
}
typedef struct {
  BLGlyphBufferCore gb;
  BLTextMetrics text_metrics;
  BLFontMetrics font_metrics;
} shaped_text_t;
void shape_text_run(const BLFontCore* font, double letter_spacing_px,
                    const char* text, shaped_text_t* out) {
  memset(&out->text_metrics, 0, sizeof(out->text_metrics));
  memset(&out->font_metrics, 0, sizeof(out->font_metrics));
  bl_glyph_buffer_init(&out->gb);
  bl_font_get_metrics(font, &out->font_metrics);
  if (text == nullptr || text[0] == '\0') {
    return;
  }

  bl_glyph_buffer_set_text(&out->gb, text, strlen(text), BL_TEXT_ENCODING_UTF8);
  bl_font_shape(font, &out->gb);

  BLFontMatrix fm;
  bl_font_get_matrix(font, &fm);
  size_t gb_size = bl_glyph_buffer_get_size(&out->gb);
  if (letter_spacing_px != 0.0 && gb_size > 0 && fm.m00 != 0.0) {
    int delta_design = static_cast<int>(lround(letter_spacing_px / fm.m00));
    BLGlyphPlacement* placements = const_cast<BLGlyphPlacement*>(
        bl_glyph_buffer_get_placement_data(&out->gb));
    if (placements != nullptr) {
      for (size_t i = 0; i < gb_size; i++) {
        placements[i].advance.x += delta_design;
      }
    }
  }

  bl_font_get_text_metrics(font, &out->gb, &out->text_metrics);
}
BLPoint compute_text_alignment_offset(const ContextTextState* state,
                                      const BLTextMetrics* tm,
                                      const BLFontMetrics* fm) {
  const char* align = state->text_align;
  bool is_rtl = strcmp(state->direction, "rtl") == 0;
  if (strcmp(align, "start") == 0) {
    align = is_rtl ? "right" : "left";
  } else if (strcmp(align, "end") == 0) {
    align = is_rtl ? "left" : "right";
  }

  double dx = 0.0;
  if (strcmp(align, "center") == 0) {
    dx = -0.5 * tm->advance.x;
  } else if (strcmp(align, "right") == 0) {
    dx = -tm->advance.x;
  }

  double dy = 0.0;
  const char* baseline = state->text_baseline;
  if (strcmp(baseline, "top") == 0) {
    dy = fm->ascent;
  } else if (strcmp(baseline, "hanging") == 0) {
    dy = fm->ascent * 0.8;
  } else if (strcmp(baseline, "middle") == 0) {
    dy = 0.5 * (fm->ascent - fm->descent);
  } else if (strcmp(baseline, "ideographic") == 0 ||
             strcmp(baseline, "bottom") == 0) {
    dy = -fm->descent;
  }

  BLPoint pt = {dx, dy};
  return pt;
}

typedef struct {
  const BLFontCore* font;
  const BLGlyphRun* glyph_run;
  double x;
  double y;
  BLPoint offset;
  double scale_x;
  bool is_stroke;
} draw_text_args_t;
void op_draw_text(BLContextCore* c, void* ud) {
  const draw_text_args_t* a = static_cast<const draw_text_args_t*>(ud);
  if (a->scale_x < 1.0) {
    bl_context_save(c, nullptr);
    double tr[2] = {a->x, a->y};
    double sc[2] = {a->scale_x, 1.0};
    bl_context_apply_transform_op(c, BL_TRANSFORM_OP_TRANSLATE, tr);
    bl_context_apply_transform_op(c, BL_TRANSFORM_OP_SCALE, sc);
    if (a->is_stroke) {
      bl_context_stroke_glyph_run_d(c, &a->offset, a->font, a->glyph_run);
    } else {
      bl_context_fill_glyph_run_d(c, &a->offset, a->font, a->glyph_run);
    }
    bl_context_restore(c, nullptr);
  } else {
    BLPoint pt = {a->x + a->offset.x, a->y + a->offset.y};
    if (a->is_stroke) {
      bl_context_stroke_glyph_run_d(c, &pt, a->font, a->glyph_run);
    } else {
      bl_context_fill_glyph_run_d(c, &pt, a->font, a->glyph_run);
    }
  }
}

void Context::RenderText(const char* text, double x, double y,
                         bool has_max_width, double max_width, bool is_stroke) {
  if (!isfinite(x) || !isfinite(y)) {
    return;
  }
  if (has_max_width && (!isfinite(max_width) || max_width <= 0.0)) {
    return;
  }

  const BLFontCore* font = EnsureFontResolved();
  shaped_text_t shaped;
  shape_text_run(font, text_state_.letter_spacing_px, text, &shaped);
  if (bl_glyph_buffer_get_size(&shaped.gb) == 0) {
    bl_glyph_buffer_destroy(&shaped.gb);
    return;
  }

  BLPoint offset = compute_text_alignment_offset(
      &text_state_, &shaped.text_metrics, &shaped.font_metrics);
  double scale_x = 1.0;
  if (has_max_width && shaped.text_metrics.advance.x > max_width &&
      shaped.text_metrics.advance.x > 0.0) {
    scale_x = max_width / shaped.text_metrics.advance.x;
  }

  draw_text_args_t args;
  args.font = font;
  args.glyph_run = bl_glyph_buffer_get_glyph_run(&shaped.gb);
  args.x = x;
  args.y = y;
  args.offset = offset;
  args.scale_x = scale_x;
  args.is_stroke = is_stroke;
  DrawWithClipMask(op_draw_text, &args);

  bl_glyph_buffer_destroy(&shaped.gb);
}

void Context::FillText(const char* text, double x, double y, bool has_max_width,
                       double max_width) {
  RenderText(text, x, y, has_max_width, max_width, false);
}

void Context::StrokeText(const char* text, double x, double y,
                         bool has_max_width, double max_width) {
  RenderText(text, x, y, has_max_width, max_width, true);
}

TextMetrics Context::MeasureText(const char* text) {
  const BLFontCore* font = EnsureFontResolved();
  shaped_text_t shaped;
  shape_text_run(font, text_state_.letter_spacing_px, text, &shaped);
  const BLFontMetrics* fm = &shaped.font_metrics;
  const BLTextMetrics* tm = &shaped.text_metrics;
  BLPoint offset = compute_text_alignment_offset(&text_state_, tm, fm);

  TextMetrics res;
  res.width = tm->advance.x;
  res.actual_bounding_box_left = -(tm->bounding_box.x0 + offset.x);
  res.actual_bounding_box_right = tm->bounding_box.x1 + offset.x;
  res.actual_bounding_box_ascent = fm->ascent - offset.y;
  res.actual_bounding_box_descent = fm->descent + offset.y;
  res.font_bounding_box_ascent = fm->ascent - offset.y;
  res.font_bounding_box_descent = fm->descent + offset.y;
  res.em_height_ascent = fm->ascent - offset.y;
  res.em_height_descent = fm->descent + offset.y;

  bl_glyph_buffer_destroy(&shaped.gb);
  return res;
}

/* --- Image drawing & ImageData --- */

typedef struct {
  const BLImageCore* image;
  BLRect dst;
  BLRectI src;
} draw_image_args_t;
void op_draw_image(BLContextCore* c, void* ud) {
  const draw_image_args_t* a = static_cast<const draw_image_args_t*>(ud);
  bl_context_blit_scaled_image_d(c, &a->dst, a->image, &a->src);
}
void Context::DrawImageSub(const BLImageCore& image, const BLRect& dst,
                           const BLRectI& src) {
  if (bl_image_is_empty(&image) || dst.w <= 0.0 || dst.h <= 0.0 || src.w <= 0 ||
      src.h <= 0) {
    return;
  }
  draw_image_args_t args = {&image, dst, src};
  DrawWithClipMask(op_draw_image, &args);
}

void Context::DrawImageRect(const BLImageCore& image, const BLRect& dst) {
  BLImageData data;
  if (bl_image_get_data(&image, &data) != BL_SUCCESS || data.size.w <= 0 ||
      data.size.h <= 0) {
    return;
  }
  BLRectI src = {0, 0, data.size.w, data.size.h};
  DrawImageSub(image, dst, src);
}

void Context::DrawImageXy(const BLImageCore& image, double dx, double dy) {
  BLImageData data;
  if (bl_image_get_data(&image, &data) != BL_SUCCESS || data.size.w <= 0 ||
      data.size.h <= 0) {
    return;
  }
  BLRect dst = {dx, dy, static_cast<double>(data.size.w),
                static_cast<double>(data.size.h)};
  BLRectI src = {0, 0, data.size.w, data.size.h};
  DrawImageSub(image, dst, src);
}

Status Context::GetImageData(int sx, int sy, int sw, int sh,
                             PixelBuf& out_pixels) {
  qps::RenderCtxHandle ref = {
      &context_, canvas_ != nullptr ? &canvas_->surface_ : nullptr};
  return qps::ContextGetImageData(ref, sx, sy, sw, sh, out_pixels);
}

void Context::PutImageData(const ImageData& data, int dx, int dy,
                           const BLRectI& dirty_rect) {
  qps::RenderCtxHandle ref = {
      &context_, canvas_ != nullptr ? &canvas_->surface_ : nullptr};
  qps::PixelData pd = {data.width, data.height, data.data, data.data_len};
  qps::RectI rect = {dirty_rect.x, dirty_rect.y, dirty_rect.w, dirty_rect.h};
  qps::ContextPutImageData(ref, pd, dx, dy, rect);
}

/* --- Properties --- */

bool Context::image_smoothing_enabled() const {
  return image_smoothing_enabled_;
}

void Context::SetImageSmoothingEnabled(bool enabled) {
  image_smoothing_enabled_ = enabled;
  bl_context_set_hint(
      &context_, BL_CONTEXT_HINT_PATTERN_QUALITY,
      enabled ? BL_PATTERN_QUALITY_BILINEAR : BL_PATTERN_QUALITY_NEAREST);
}

void Context::SetLineDash(const double* segments, size_t count) {
  qps::RenderCtxHandle ref = {
      &context_, canvas_ != nullptr ? &canvas_->surface_ : nullptr};
  qps::ContextSetLineDash(ref, segments, count);
}

Status Context::GetLineDash(LineDashBuf& out_segs) const {
  qps::RenderCtxHandle ref = {const_cast<BLContextCore*>(&context_), nullptr};
  return qps::ContextGetLineDash(ref, out_segs);
}

double Context::line_dash_offset() const {
  return bl_context_get_stroke_dash_offset(&context_);
}

void Context::SetLineDashOffset(double offset) {
  if (isfinite(offset)) {
    bl_context_set_stroke_dash_offset(&context_, offset);
  }
}

double Context::line_width() const {
  return bl_context_get_stroke_width(&context_);
}

void Context::SetLineWidth(double width) {
  if (isfinite(width) && width > 0.0) {
    bl_context_set_stroke_width(&context_, width);
  }
}

const char* Context::line_cap() const {
  switch (bl_context_get_stroke_cap(&context_, BL_STROKE_CAP_POSITION_START)) {
    case BL_STROKE_CAP_ROUND:
      return "round";
    case BL_STROKE_CAP_SQUARE:
      return "square";
    default:
      return "butt";
  }
}

void Context::SetLineCap(const char* cap) {
  if (cap == nullptr) return;
  if (strcmp(cap, "butt") == 0) {
    bl_context_set_stroke_caps(&context_, BL_STROKE_CAP_BUTT);
  } else if (strcmp(cap, "round") == 0) {
    bl_context_set_stroke_caps(&context_, BL_STROKE_CAP_ROUND);
  } else if (strcmp(cap, "square") == 0) {
    bl_context_set_stroke_caps(&context_, BL_STROKE_CAP_SQUARE);
  }
}

const char* Context::line_join() const {
  switch (bl_context_get_stroke_join(&context_)) {
    case BL_STROKE_JOIN_ROUND:
      return "round";
    case BL_STROKE_JOIN_BEVEL:
      return "bevel";
    default:
      return "miter";
  }
}

void Context::SetLineJoin(const char* join) {
  if (join == nullptr) return;
  if (strcmp(join, "round") == 0) {
    bl_context_set_stroke_join(&context_, BL_STROKE_JOIN_ROUND);
  } else if (strcmp(join, "bevel") == 0) {
    bl_context_set_stroke_join(&context_, BL_STROKE_JOIN_BEVEL);
  } else if (strcmp(join, "miter") == 0) {
    bl_context_set_stroke_join(&context_, BL_STROKE_JOIN_MITER_CLIP);
  }
}

double Context::miter_limit() const {
  return bl_context_get_stroke_miter_limit(&context_);
}

void Context::SetMiterLimit(double limit) {
  if (isfinite(limit) && limit > 0.0) {
    bl_context_set_stroke_miter_limit(&context_, limit);
  }
}

double Context::global_alpha() const {
  return bl_context_get_global_alpha(&context_);
}

void Context::SetGlobalAlpha(double alpha) {
  if (isfinite(alpha) && alpha >= 0.0 && alpha <= 1.0) {
    bl_context_set_global_alpha(&context_, alpha);
  }
}

typedef struct {
  const char* name;
  BLCompOp op;
} comp_op_entry_t;
const comp_op_entry_t kCompOps[] = {
    {"source-over", BL_COMP_OP_SRC_OVER},
    {"source-in", BL_COMP_OP_SRC_IN},
    {"source-out", BL_COMP_OP_SRC_OUT},
    {"source-atop", BL_COMP_OP_SRC_ATOP},
    {"destination-over", BL_COMP_OP_DST_OVER},
    {"destination-in", BL_COMP_OP_DST_IN},
    {"destination-out", BL_COMP_OP_DST_OUT},
    {"destination-atop", BL_COMP_OP_DST_ATOP},
    {"lighter", BL_COMP_OP_PLUS},
    {"copy", BL_COMP_OP_SRC_COPY},
    {"xor", BL_COMP_OP_XOR},
    {"multiply", BL_COMP_OP_MULTIPLY},
    {"screen", BL_COMP_OP_SCREEN},
    {"overlay", BL_COMP_OP_OVERLAY},
    {"darken", BL_COMP_OP_DARKEN},
    {"lighten", BL_COMP_OP_LIGHTEN},
    {"color-dodge", BL_COMP_OP_COLOR_DODGE},
    {"color-burn", BL_COMP_OP_COLOR_BURN},
    {"hard-light", BL_COMP_OP_HARD_LIGHT},
    {"soft-light", BL_COMP_OP_SOFT_LIGHT},
    {"difference", BL_COMP_OP_DIFFERENCE},
    {"exclusion", BL_COMP_OP_EXCLUSION},
};
const char* Context::global_composite_operation() const {
  BLCompOp op = bl_context_get_comp_op(&context_);
  for (const auto& entry : kCompOps) {
    if (entry.op == op) {
      return entry.name;
    }
  }
  return "source-over";
}

void Context::SetGlobalCompositeOperation(const char* op) {
  if (op == nullptr) {
    return;
  }
  for (const auto& entry : kCompOps) {
    if (strcmp(entry.name, op) == 0) {
      bl_context_set_comp_op(&context_, entry.op);
      return;
    }
  }
}

const char* Context::font() const { return text_state_.font_str; }

void Context::SetFont(const char* font) {
  if (font == nullptr || strcmp(font, text_state_.font_str) == 0) {
    return;
  }

  ContextFontCacheEntry* cached = FontCacheFind(font);
  if (cached != nullptr) {
    snprintf(text_state_.font_str, sizeof(text_state_.font_str), "%s", font);
    text_state_.font_spec = cached->spec;
    bl_font_assign_weak(&text_state_.font, &cached->font);
    text_state_.font_valid = true;
    double spacing = 0.0;
    if (qps::TryParseCssLetterSpacing(text_state_.letter_spacing_str,
                                      text_state_.font_spec.size_px, spacing)) {
      text_state_.letter_spacing_px = spacing;
    }
    return;
  }

  qps::ParsedFontSpec spec;
  if (!qps::TryParseCssFont(font, spec)) {
    return;
  }

  BLFontCore resolved;
  bl_font_init(&resolved);
  FontRegistry::Get().Resolve(spec, resolved);

  snprintf(text_state_.font_str, sizeof(text_state_.font_str), "%s", font);
  text_state_.font_spec = spec;
  bl_font_assign_weak(&text_state_.font, &resolved);
  text_state_.font_valid = true;

  FontCachePut(font, &spec, &resolved);
  bl_font_destroy(&resolved);

  double spacing = 0.0;
  if (qps::TryParseCssLetterSpacing(text_state_.letter_spacing_str,
                                    text_state_.font_spec.size_px, spacing)) {
    text_state_.letter_spacing_px = spacing;
  }
}

const char* Context::text_align() const { return text_state_.text_align; }

void Context::SetTextAlign(const char* align) {
  if (align == nullptr) return;
  if (strcmp(align, "start") == 0 || strcmp(align, "end") == 0 ||
      strcmp(align, "left") == 0 || strcmp(align, "right") == 0 ||
      strcmp(align, "center") == 0) {
    snprintf(text_state_.text_align, sizeof(text_state_.text_align), "%s",
             align);
  }
}

const char* Context::text_baseline() const { return text_state_.text_baseline; }

void Context::SetTextBaseline(const char* baseline) {
  if (baseline == nullptr) return;
  if (strcmp(baseline, "top") == 0 || strcmp(baseline, "hanging") == 0 ||
      strcmp(baseline, "middle") == 0 || strcmp(baseline, "alphabetic") == 0 ||
      strcmp(baseline, "ideographic") == 0 || strcmp(baseline, "bottom") == 0) {
    snprintf(text_state_.text_baseline, sizeof(text_state_.text_baseline), "%s",
             baseline);
  }
}

const char* Context::direction() const { return text_state_.direction; }

void Context::SetDirection(const char* dir) {
  if (dir == nullptr) return;
  if (strcmp(dir, "ltr") == 0 || strcmp(dir, "rtl") == 0 ||
      strcmp(dir, "inherit") == 0) {
    snprintf(text_state_.direction, sizeof(text_state_.direction), "%s", dir);
  }
}

const char* Context::letter_spacing() const {
  return text_state_.letter_spacing_str;
}

void Context::SetLetterSpacing(const char* spacing) {
  if (spacing == nullptr) return;
  double px = 0.0;
  if (qps::TryParseCssLetterSpacing(spacing, text_state_.font_spec.size_px,
                                    px)) {
    snprintf(text_state_.letter_spacing_str,
             sizeof(text_state_.letter_spacing_str), "%s", spacing);
    text_state_.letter_spacing_px = px;
  }
}

}  // namespace qps
