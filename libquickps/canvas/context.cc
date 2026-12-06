#include "libquickps/canvas/context.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "libquickps/canvas/base64.h"
#include "libquickps/canvas/bl.h"
#include "libquickps/canvas/context_ops.h"
#include "libquickps/owned.h"

#define QPS_PI 3.14159265358979323846
#define QPS_TWO_PI (2.0 * QPS_PI)

namespace qps {

struct Canvas {
  int width;
  int height;
  BLImageCore surface;
  Context* active_context;
  OnDrawFn on_draw;
  void* on_draw_user_data;
};

typedef struct {
  char font_str[256];
  qps::ParsedFontSpec font_spec;
  BLFontCore font;
  bool font_valid;
  char text_align[16];
  char text_baseline[16];
  char direction[16];
  char letter_spacing_str[64];
  double letter_spacing_px;
} text_state_t;

typedef struct {
  bool has_mask;
  BLImageCore mask;
} clip_entry_t;

typedef struct {
  char* key;
  qps::ParsedFontSpec spec;
  BLFontCore font;
} font_cache_entry_t;

struct Context {
  Canvas* canvas;
  BLContextCore context;
  BLPathCore path;

  bool has_clip_mask;
  BLImageCore clip_mask;
  clip_entry_t* clip_stack;
  size_t clip_stack_len;
  size_t clip_stack_cap;

  text_state_t text_state;
  text_state_t* text_stack;
  size_t text_stack_len;
  size_t text_stack_cap;

  font_cache_entry_t* font_cache;
  size_t font_cache_len;
  size_t font_cache_cap;

  bool image_smoothing_enabled;
};
bool bl_image_is_empty(const BLImageCore* img) {
  BLImageData data;
  if (bl_image_get_data(img, &data) != BL_SUCCESS) {
    return true;
  }
  return data.size.w <= 0 || data.size.h <= 0;
}

void text_state_init(text_state_t* ts) {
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

void text_state_copy(text_state_t* dst, const text_state_t* src) {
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

void text_state_destroy(text_state_t* ts) {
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

void context_clear_stacks(Context* ctx) {
  for (size_t i = 0; i < ctx->clip_stack_len; i++) {
    if (ctx->clip_stack[i].has_mask) {
      bl_image_destroy(&ctx->clip_stack[i].mask);
    }
  }
  ctx->clip_stack_len = 0;

  for (size_t i = 0; i < ctx->text_stack_len; i++) {
    text_state_destroy(&ctx->text_stack[i]);
  }
  ctx->text_stack_len = 0;

  if (ctx->has_clip_mask) {
    bl_image_destroy(&ctx->clip_mask);
    ctx->has_clip_mask = false;
  }
}
typedef void (*draw_op_fn)(BLContextCore* bl_ctx, void* user_data);
void draw_with_clip_mask(Context* ctx, draw_op_fn fn, void* user_data) {
  if (!ctx->has_clip_mask) {
    fn(&ctx->context, user_data);
    return;
  }

  BLSize target_size = {0.0, 0.0};
  bl_context_get_target_size(&ctx->context, &target_size);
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
    bl_context_get_hints(&ctx->context, &hints);
    bl_context_set_hints(layer_ctx.raw(), &hints);
    bl_context_set_global_alpha(layer_ctx.raw(),
                                bl_context_get_global_alpha(&ctx->context));
    bl_context_set_fill_rule(layer_ctx.raw(),
                             bl_context_get_fill_rule(&ctx->context));

    {
      qps::BlStrokeOptions stroke_opts;
      bl_context_get_stroke_options(&ctx->context, stroke_opts.raw());
      bl_context_set_stroke_options(layer_ctx.raw(), stroke_opts.raw());
    }

    {
      qps::BlVar fill_style;
      bl_context_get_fill_style(&ctx->context, fill_style.raw());
      bl_context_set_fill_style(layer_ctx.raw(), fill_style.raw());
    }
    bl_context_set_fill_alpha(layer_ctx.raw(),
                              bl_context_get_fill_alpha(&ctx->context));

    {
      qps::BlVar stroke_style;
      bl_context_get_stroke_style(&ctx->context, stroke_style.raw());
      bl_context_set_stroke_style(layer_ctx.raw(), stroke_style.raw());
    }
    bl_context_set_stroke_alpha(layer_ctx.raw(),
                                bl_context_get_stroke_alpha(&ctx->context));

    BLMatrix2D user_tx;
    bl_context_get_user_transform(&ctx->context, &user_tx);
    bl_context_apply_transform_op(layer_ctx.raw(), BL_TRANSFORM_OP_ASSIGN,
                                  &user_tx);

    fn(layer_ctx.raw(), user_data);

    bl_context_apply_transform_op(layer_ctx.raw(), BL_TRANSFORM_OP_RESET,
                                  nullptr);
    bl_context_set_comp_op(layer_ctx.raw(), BL_COMP_OP_DST_IN);
    BLPointI zero = {0, 0};
    bl_context_blit_image_i(layer_ctx.raw(), &zero, &ctx->clip_mask, nullptr);
  }

  BLPointI zero = {0, 0};
  bl_context_save(&ctx->context, nullptr);
  bl_context_apply_transform_op(&ctx->context, BL_TRANSFORM_OP_RESET, nullptr);
  bl_context_set_global_alpha(&ctx->context, 1.0);
  bl_context_blit_image_i(&ctx->context, &zero, layer.raw(), nullptr);
  bl_context_restore(&ctx->context, nullptr);
}

/* --- Canvas implementation --- */
Canvas* CanvasCreate(int width, int height) {
  if (width > kMaxCanvasDim || height > kMaxCanvasDim) {
    return nullptr;
  }
  Canvas* canvas = static_cast<Canvas*>(calloc(1, sizeof(Canvas)));
  if (canvas == nullptr) {
    return nullptr;
  }
  canvas->width = width;
  canvas->height = height;
  bl_image_init(&canvas->surface);
  if (width > 0 && height > 0) {
    if (bl_image_create(&canvas->surface, width, height, BL_FORMAT_PRGB32) !=
        BL_SUCCESS) {
      bl_image_destroy(&canvas->surface);
      free(canvas);
      return nullptr;
    }
    qps::BlContext tmp(&canvas->surface, nullptr);
    bl_context_clear_all(tmp.raw());
  }
  return canvas;
}

void CanvasDestroy(Canvas* canvas) {
  if (canvas == nullptr) {
    return;
  }
  if (canvas->active_context != nullptr) {
    ContextDetachCanvas(canvas->active_context);
    canvas->active_context = nullptr;
  }
  bl_image_destroy(&canvas->surface);
  free(canvas);
}

BLImageCore* CanvasSurface(Canvas* canvas) { return &canvas->surface; }

const BLImageCore* CanvasSurfaceConst(const Canvas* canvas) {
  return &canvas->surface;
}

int CanvasWidth(const Canvas* canvas) { return canvas->width; }

int CanvasHeight(const Canvas* canvas) { return canvas->height; }
void canvas_resize(Canvas* canvas) {
  if (canvas->width > 0 && canvas->height > 0) {
    bl_image_create(&canvas->surface, canvas->width, canvas->height,
                    BL_FORMAT_PRGB32);
    qps::BlContext tmp(&canvas->surface, nullptr);
    bl_context_clear_all(tmp.raw());
  } else {
    bl_image_reset(&canvas->surface);
  }
  if (canvas->active_context != nullptr) {
    ContextRebind(canvas->active_context);
  }
}
void CanvasSetWidth(Canvas* canvas, int width) {
  if (canvas->width == width) {
    return;
  }
  canvas->width = width < 0 ? 0 : width;
  canvas_resize(canvas);
}

void CanvasSetHeight(Canvas* canvas, int height) {
  if (canvas->height == height) {
    return;
  }
  canvas->height = height < 0 ? 0 : height;
  canvas_resize(canvas);
}

const char* CanvasGetAttribute(const Canvas* canvas, const char* attr) {
  (void)canvas;
  (void)attr;
  return "nope";
}

bool CanvasHasAttribute(const Canvas* canvas, const char* attr) {
  (void)canvas;
  (void)attr;
  return false;
}

bool CanvasWrite(const Canvas* canvas, const char* path) {
  if (canvas == nullptr || path == nullptr) {
    return false;
  }
  return bl_image_write_to_file(&canvas->surface, path, nullptr) == BL_SUCCESS;
}

char* CanvasToDataUrl(const Canvas* canvas, const char* type) {
  if (canvas == nullptr || bl_image_is_empty(&canvas->surface)) {
    return strdup("data:image/png;base64,");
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
  if (bl_image_write_to_data(&canvas->surface, buffer.raw(), codec.raw()) !=
      BL_SUCCESS) {
    return strdup("");
  }

  const uint8_t* raw =
      static_cast<const uint8_t*>(bl_array_get_data(buffer.raw()));
  size_t raw_size = bl_array_get_size(buffer.raw());
  qps::OwnedBuf<char> b64(qps::Base64Encode(raw, raw_size));
  if (!b64.ok()) {
    return strdup("");
  }

  size_t total = strlen("data:") + strlen(mime) + strlen(";base64,") +
                 strlen(b64.get()) + 1u;
  char* out = static_cast<char*>(malloc(total));
  if (out != nullptr) {
    snprintf(out, total, "data:%s;base64,%s", mime, b64.get());
  }
  return out;
}

void CanvasSetOnDraw(Canvas* canvas, OnDrawFn fn, void* user_data) {
  canvas->on_draw = fn;
  canvas->on_draw_user_data = user_data;
}

void CanvasInvokeOnDraw(Canvas* canvas) {
  if (canvas != nullptr && canvas->on_draw != nullptr) {
    canvas->on_draw(canvas, canvas->on_draw_user_data);
  }
}

/* --- Context2D implementation --- */

Context* ContextCreate(Canvas* canvas) {
  Context* ctx = static_cast<Context*>(calloc(1, sizeof(Context)));
  if (ctx == nullptr) {
    return nullptr;
  }
  ctx->canvas = canvas;
  bl_context_init(&ctx->context);
  bl_path_init(&ctx->path);
  text_state_init(&ctx->text_state);
  ctx->image_smoothing_enabled = true;

  if (canvas != nullptr && !bl_image_is_empty(&canvas->surface)) {
    bl_context_begin(&ctx->context, &canvas->surface, nullptr);
    BLRgba black = {0.0f, 0.0f, 0.0f, 1.0f};
    bl_context_set_fill_style_rgba(&ctx->context, &black);
    bl_context_set_stroke_style_rgba(&ctx->context, &black);
  }
  if (canvas != nullptr) {
    canvas->active_context = ctx;
  }
  return ctx;
}

void ContextDestroy(Context* ctx) {
  if (ctx == nullptr) {
    return;
  }
  if (ctx->canvas != nullptr) {
    if (ctx->canvas->active_context == ctx) {
      ctx->canvas->active_context = nullptr;
    }
    ctx->canvas = nullptr;
  }
  context_clear_stacks(ctx);
  free(ctx->clip_stack);
  free(ctx->text_stack);

  for (size_t i = 0; i < ctx->font_cache_len; i++) {
    free(ctx->font_cache[i].key);
    bl_font_destroy(&ctx->font_cache[i].font);
  }
  free(ctx->font_cache);

  text_state_destroy(&ctx->text_state);
  bl_path_destroy(&ctx->path);
  /* Work around Blend2D rastercontext.cpp forgetting .dcast() on stroke_options
   * dtor. */
  ContextSetLineDash(ctx, nullptr, 0);
  bl_context_end(&ctx->context);
  bl_context_destroy(&ctx->context);
  free(ctx);
}

Canvas* ContextCanvas(const Context* ctx) { return ctx->canvas; }

void ContextDetachCanvas(Context* ctx) { ctx->canvas = nullptr; }

void ContextRebind(Context* ctx) {
  bl_context_end(&ctx->context);
  if (ctx->canvas != nullptr && !bl_image_is_empty(&ctx->canvas->surface)) {
    bl_context_begin(&ctx->context, &ctx->canvas->surface, nullptr);
    BLRgba black = {0.0f, 0.0f, 0.0f, 1.0f};
    bl_context_set_fill_style_rgba(&ctx->context, &black);
    bl_context_set_stroke_style_rgba(&ctx->context, &black);
  }
  bl_path_clear(&ctx->path);
  context_clear_stacks(ctx);
  text_state_destroy(&ctx->text_state);
  text_state_init(&ctx->text_state);
}

BLContextCore* ContextBl(Context* ctx) { return &ctx->context; }

bool ContextSave(Context* ctx) {
  if (ctx->clip_stack_len >= kMaxSaveDepth) {
    return false;
  }
  if (ctx->clip_stack_len == ctx->clip_stack_cap) {
    size_t new_cap = ctx->clip_stack_cap == 0 ? 16u : ctx->clip_stack_cap * 2u;
    if (new_cap > kMaxSaveDepth) {
      new_cap = kMaxSaveDepth;
    }
    clip_entry_t* new_clip = static_cast<clip_entry_t*>(
        realloc(ctx->clip_stack, new_cap * sizeof(clip_entry_t)));
    if (new_clip == nullptr) {
      return false;
    }
    ctx->clip_stack = new_clip;
    ctx->clip_stack_cap = new_cap;
  }
  if (ctx->text_stack_len == ctx->text_stack_cap) {
    size_t new_cap = ctx->text_stack_cap == 0 ? 16u : ctx->text_stack_cap * 2u;
    if (new_cap > kMaxSaveDepth) {
      new_cap = kMaxSaveDepth;
    }
    text_state_t* new_text = static_cast<text_state_t*>(
        realloc(ctx->text_stack, new_cap * sizeof(text_state_t)));
    if (new_text == nullptr) {
      return false;
    }
    ctx->text_stack = new_text;
    ctx->text_stack_cap = new_cap;
  }

  clip_entry_t* ce = &ctx->clip_stack[ctx->clip_stack_len++];
  ce->has_mask = ctx->has_clip_mask;
  if (ctx->has_clip_mask) {
    bl_image_init_weak(&ce->mask, &ctx->clip_mask);
  }

  text_state_t* ts = &ctx->text_stack[ctx->text_stack_len++];
  bl_font_init(&ts->font);
  text_state_copy(ts, &ctx->text_state);

  bl_context_save(&ctx->context, nullptr);
  return true;
}

void ContextRestore(Context* ctx) {
  if (ctx->clip_stack_len > 0) {
    clip_entry_t* ce = &ctx->clip_stack[--ctx->clip_stack_len];
    if (ctx->has_clip_mask) {
      bl_image_destroy(&ctx->clip_mask);
      ctx->has_clip_mask = false;
    }
    if (ce->has_mask) {
      bl_image_init_move(&ctx->clip_mask, &ce->mask);
      ctx->has_clip_mask = true;
    }
  }
  if (ctx->text_stack_len > 0) {
    text_state_t* ts = &ctx->text_stack[--ctx->text_stack_len];
    text_state_copy(&ctx->text_state, ts);
    text_state_destroy(ts);
  }
  bl_context_restore(&ctx->context, nullptr);
}

void ContextScale(Context* ctx, double x, double y) {
  double params[2] = {x, y};
  bl_context_apply_transform_op(&ctx->context, BL_TRANSFORM_OP_SCALE, params);
}

void ContextRotate(Context* ctx, double angle) {
  bl_context_apply_transform_op(&ctx->context, BL_TRANSFORM_OP_ROTATE, &angle);
}

void ContextTranslate(Context* ctx, double x, double y) {
  double params[2] = {x, y};
  bl_context_apply_transform_op(&ctx->context, BL_TRANSFORM_OP_TRANSLATE,
                                params);
}

void ContextTransform(Context* ctx, double a, double b, double c, double d,
                      double e, double f) {
  BLMatrix2D m(a, b, c, d, e, f);
  bl_context_apply_transform_op(&ctx->context, BL_TRANSFORM_OP_TRANSFORM, &m);
}

void ContextSetTransform(Context* ctx, double a, double b, double c, double d,
                         double e, double f) {
  BLMatrix2D m(a, b, c, d, e, f);
  bl_context_apply_transform_op(&ctx->context, BL_TRANSFORM_OP_ASSIGN, &m);
}

void ContextCreateLinearGradient(Context* ctx, double x0, double y0, double x1,
                                 double y1, Style* out_style) {
  (void)ctx;
  BLLinearGradientValues vals = {x0, y0, x1, y1};
  BLGradientCore grad;
  bl_gradient_init_as(&grad, BL_GRADIENT_TYPE_LINEAR, &vals, BL_EXTEND_MODE_PAD,
                      nullptr, 0, nullptr);
  StyleInitGradient(*out_style, grad);
  bl_gradient_destroy(&grad);
}

void ContextCreateRadialGradient(Context* ctx, double x0, double y0, double r0,
                                 double x1, double y1, double r1,
                                 Style* out_style) {
  (void)ctx;
  BLRadialGradientValues vals = {x1, y1, x0, y0, r1, r0};
  BLGradientCore grad;
  bl_gradient_init_as(&grad, BL_GRADIENT_TYPE_RADIAL, &vals, BL_EXTEND_MODE_PAD,
                      nullptr, 0, nullptr);
  StyleInitGradient(*out_style, grad);
  bl_gradient_destroy(&grad);
}

void ContextCreatePattern(Context* ctx, const Canvas* image,
                          const char* repetition, Style* out_style) {
  (void)ctx;
  BLPatternCore pat;
  bl_pattern_init_as(&pat, &image->surface, nullptr,
                     parse_extend_mode(repetition), nullptr);
  StyleInitPattern(*out_style, pat);
  bl_pattern_destroy(&pat);
}

void ContextClearRect(Context* ctx, double x, double y, double w, double h) {
  BLRect rect = {x, y, w, h};
  if (!ctx->has_clip_mask) {
    bl_context_clear_rect_d(&ctx->context, &rect);
    return;
  }

  BLSize target_size = {0.0, 0.0};
  bl_context_get_target_size(&ctx->context, &target_size);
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
  bl_context_get_user_transform(&ctx->context, &user_tx);
  bl_context_apply_transform_op(&layer_ctx, BL_TRANSFORM_OP_ASSIGN, &user_tx);
  bl_context_set_fill_style_rgba32(&layer_ctx, 0xFFFFFFFFu);
  bl_context_fill_rect_d(&layer_ctx, &rect);
  bl_context_apply_transform_op(&layer_ctx, BL_TRANSFORM_OP_RESET, nullptr);
  bl_context_set_comp_op(&layer_ctx, BL_COMP_OP_DST_IN);
  BLPointI zero = {0, 0};
  bl_context_blit_image_i(&layer_ctx, &zero, &ctx->clip_mask, nullptr);
  bl_context_end(&layer_ctx);
  bl_context_destroy(&layer_ctx);

  bl_context_save(&ctx->context, nullptr);
  bl_context_apply_transform_op(&ctx->context, BL_TRANSFORM_OP_RESET, nullptr);
  bl_context_set_comp_op(&ctx->context, BL_COMP_OP_DST_OUT);
  bl_context_blit_image_i(&ctx->context, &zero, &layer, nullptr);
  bl_context_restore(&ctx->context, nullptr);

  bl_image_destroy(&layer);
}
void op_fill_rect(BLContextCore* c, void* ud) {
  bl_context_fill_rect_d(c, static_cast<const BLRect*>(ud));
}

void op_stroke_rect(BLContextCore* c, void* ud) {
  bl_context_stroke_rect_d(c, static_cast<const BLRect*>(ud));
}
void ContextFillRect(Context* ctx, double x, double y, double w, double h) {
  if (w == 0.0 || h == 0.0) {
    return;
  }
  BLRect r = {x, y, w, h};
  draw_with_clip_mask(ctx, op_fill_rect, &r);
}

void ContextStrokeRect(Context* ctx, double x, double y, double w, double h) {
  if (w == 0.0 || h == 0.0) {
    return;
  }
  BLRect r = {x, y, w, h};
  draw_with_clip_mask(ctx, op_stroke_rect, &r);
}

void ContextBeginPath(Context* ctx) { bl_path_clear(&ctx->path); }

void ContextClosePath(Context* ctx) { bl_path_close(&ctx->path); }

void ContextMoveTo(Context* ctx, double x, double y) {
  bl_path_move_to(&ctx->path, x, y);
}

void ContextLineTo(Context* ctx, double x, double y) {
  bl_path_line_to(&ctx->path, x, y);
}

void ContextQuadraticCurveTo(Context* ctx, double cpx, double cpy, double x,
                             double y) {
  bl_path_quad_to(&ctx->path, cpx, cpy, x, y);
}

void ContextBezierCurveTo(Context* ctx, double cp1x, double cp1y, double cp2x,
                          double cp2y, double x, double y) {
  bl_path_cubic_to(&ctx->path, cp1x, cp1y, cp2x, cp2y, x, y);
}

bool ContextArcTo(Context* ctx, double x1, double y1, double x2, double y2,
                  double radius) {
  if (!isfinite(x1) || !isfinite(y1) || !isfinite(x2) || !isfinite(y2) ||
      !isfinite(radius)) {
    return true;
  }
  if (radius < 0.0) {
    return false;
  }

  BLPoint p0;
  if (bl_path_get_last_vertex(&ctx->path, &p0) != BL_SUCCESS) {
    bl_path_move_to(&ctx->path, x1, y1);
    return true;
  }

  double dx0 = p0.x - x1;
  double dy0 = p0.y - y1;
  double len0 = hypot(dx0, dy0);

  double dx1 = x2 - x1;
  double dy1 = y2 - y1;
  double len1 = hypot(dx1, dy1);

  if (len0 < 1e-9 || len1 < 1e-9 || radius == 0.0) {
    bl_path_line_to(&ctx->path, x1, y1);
    return true;
  }

  double ux0 = dx0 / len0;
  double uy0 = dy0 / len0;
  double ux1 = dx1 / len1;
  double uy1 = dy1 / len1;

  double cross = ux0 * uy1 - uy0 * ux1;
  if (fabs(cross) < 1e-9) {
    bl_path_line_to(&ctx->path, x1, y1);
    return true;
  }

  double dot = ux0 * ux1 + uy0 * uy1;
  if (dot < -1.0) dot = -1.0;
  if (dot > 1.0) dot = 1.0;
  double half_angle = 0.5 * acos(dot);
  double tan_half = tan(half_angle);
  if (fabs(tan_half) < 1e-9) {
    bl_path_line_to(&ctx->path, x1, y1);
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

  bl_path_arc_to(&ctx->path, cx, cy, radius, radius, start_angle, sweep, false);
  return true;
}

void ContextRect(Context* ctx, double x, double y, double w, double h) {
  BLRect r = {x, y, w, h};
  bl_path_add_rect_d(&ctx->path, &r, BL_GEOMETRY_DIRECTION_CW);
}

bool ContextArc(Context* ctx, double x, double y, double radius,
                double start_angle, double end_angle, bool anticlockwise) {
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

  bl_path_arc_to(&ctx->path, x, y, radius, radius, start_angle, sweep, false);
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
void ContextFill(Context* ctx, const char* fill_rule) {
  if (fill_rule != nullptr) {
    bl_context_set_fill_rule(&ctx->context, parse_fill_rule(fill_rule));
  }
  draw_with_clip_mask(ctx, op_fill_path, &ctx->path);
}

void ContextStroke(Context* ctx) {
  draw_with_clip_mask(ctx, op_stroke_path, &ctx->path);
}

void ContextClip(Context* ctx, const char* fill_rule) {
  if (fill_rule != nullptr) {
    bl_context_set_fill_rule(&ctx->context, parse_fill_rule(fill_rule));
  }
  BLSize target_size = {0.0, 0.0};
  bl_context_get_target_size(&ctx->context, &target_size);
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
  bl_context_get_user_transform(&ctx->context, &user_tx);
  bl_context_apply_transform_op(&mask_ctx, BL_TRANSFORM_OP_ASSIGN, &user_tx);
  bl_context_set_fill_rule(&mask_ctx, bl_context_get_fill_rule(&ctx->context));
  bl_context_set_fill_style_rgba32(&mask_ctx, 0xFFFFFFFFu);

  BLPoint origin = {0.0, 0.0};
  bl_context_fill_path_d(&mask_ctx, &origin, &ctx->path);

  if (ctx->has_clip_mask) {
    bl_context_apply_transform_op(&mask_ctx, BL_TRANSFORM_OP_RESET, nullptr);
    bl_context_set_comp_op(&mask_ctx, BL_COMP_OP_DST_IN);
    BLPointI zero = {0, 0};
    bl_context_blit_image_i(&mask_ctx, &zero, &ctx->clip_mask, nullptr);
    bl_image_destroy(&ctx->clip_mask);
  }
  bl_context_end(&mask_ctx);
  bl_context_destroy(&mask_ctx);

  bl_image_init_move(&ctx->clip_mask, &new_mask);
  ctx->has_clip_mask = true;
}

bool ContextIsPointInPath(Context* ctx, double x, double y,
                          const char* fill_rule) {
  if (fill_rule != nullptr) {
    bl_context_set_fill_rule(&ctx->context, parse_fill_rule(fill_rule));
  }
  BLPoint pt = {x, y};
  return bl_path_hit_test(&ctx->path, &pt,
                          bl_context_get_fill_rule(&ctx->context)) ==
         BL_HIT_TEST_IN;
}

/* --- Styles --- */
void var_to_style(BLVarCore* var, Style* out_style) {
  BLObjectType type = bl_var_get_type(var);
  if (type == BL_OBJECT_TYPE_GRADIENT) {
    StyleInitGradient(*out_style,
                      *reinterpret_cast<const BLGradientCore*>(var));
    return;
  }
  if (type == BL_OBJECT_TYPE_PATTERN) {
    StyleInitPattern(*out_style, *reinterpret_cast<const BLPatternCore*>(var));
    return;
  }
  BLRgba rgba = {0.0f, 0.0f, 0.0f, 1.0f};
  if (bl_var_to_rgba(var, &rgba) == BL_SUCCESS) {
    qps::Color c = {rgba.r, rgba.g, rgba.b, rgba.a};
    StyleInitColor(*out_style, c);
    return;
  }
  StyleInitColor(*out_style, qps::MakeColor(0x000000FFu));
}
void ContextGetFillStyle(const Context* ctx, Style* out_style) {
  BLVarCore var;
  bl_var_init_null(&var);
  bl_context_get_fill_style(&ctx->context, &var);
  var_to_style(&var, out_style);
  bl_var_destroy(&var);
}

void ContextSetFillStyle(Context* ctx, const Style* style) {
  switch (style->kind) {
    case StyleKind::kColor:
      ContextSetFillColor(ctx, style->u.color);
      break;
    case StyleKind::kGradient:
      bl_context_set_fill_style(&ctx->context, &style->u.gradient);
      break;
    case StyleKind::kPattern:
      bl_context_set_fill_style(&ctx->context, &style->u.pattern);
      break;
  }
}

void ContextSetFillColor(Context* ctx, qps::Color color) {
  BLRgba rgba = {color.r, color.g, color.b, color.a};
  bl_context_set_fill_style_rgba(&ctx->context, &rgba);
}

void ContextGetStrokeStyle(const Context* ctx, Style* out_style) {
  BLVarCore var;
  bl_var_init_null(&var);
  bl_context_get_stroke_style(&ctx->context, &var);
  var_to_style(&var, out_style);
  bl_var_destroy(&var);
}

void ContextSetStrokeStyle(Context* ctx, const Style* style) {
  switch (style->kind) {
    case StyleKind::kColor:
      ContextSetStrokeColor(ctx, style->u.color);
      break;
    case StyleKind::kGradient:
      bl_context_set_stroke_style(&ctx->context, &style->u.gradient);
      break;
    case StyleKind::kPattern:
      bl_context_set_stroke_style(&ctx->context, &style->u.pattern);
      break;
  }
}

void ContextSetStrokeColor(Context* ctx, qps::Color color) {
  BLRgba rgba = {color.r, color.g, color.b, color.a};
  bl_context_set_stroke_style_rgba(&ctx->context, &rgba);
}

/* --- Font cache & text --- */
font_cache_entry_t* font_cache_find(Context* ctx, const char* key) {
  for (size_t i = 0; i < ctx->font_cache_len; i++) {
    if (strcmp(ctx->font_cache[i].key, key) == 0) {
      return &ctx->font_cache[i];
    }
  }
  return nullptr;
}

void font_cache_put(Context* ctx, const char* key,
                    const qps::ParsedFontSpec* spec, const BLFontCore* font) {
  if (ctx->font_cache_len == ctx->font_cache_cap) {
    size_t new_cap = ctx->font_cache_cap == 0 ? 16u : ctx->font_cache_cap * 2u;
    font_cache_entry_t* new_arr = static_cast<font_cache_entry_t*>(
        realloc(ctx->font_cache, new_cap * sizeof(font_cache_entry_t)));
    if (new_arr == nullptr) {
      return;
    }
    ctx->font_cache = new_arr;
    ctx->font_cache_cap = new_cap;
  }
  font_cache_entry_t* e = &ctx->font_cache[ctx->font_cache_len++];
  e->key = strdup(key);
  e->spec = *spec;
  bl_font_init_weak(&e->font, font);
}
const BLFontCore* ensure_font_resolved(Context* ctx) {
  if (!ctx->text_state.font_valid) {
    font_cache_entry_t* cached = font_cache_find(ctx, ctx->text_state.font_str);
    if (cached != nullptr) {
      ctx->text_state.font_spec = cached->spec;
      bl_font_assign_weak(&ctx->text_state.font, &cached->font);
    } else {
      FontRegistryResolve(FontRegistryGet(), ctx->text_state.font_spec,
                          ctx->text_state.font);
      font_cache_put(ctx, ctx->text_state.font_str, &ctx->text_state.font_spec,
                     &ctx->text_state.font);
    }
    ctx->text_state.font_valid = true;
  }
  return &ctx->text_state.font;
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
BLPoint compute_text_alignment_offset(const text_state_t* state,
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

void render_text(Context* ctx, const char* text, double x, double y,
                 bool has_max_width, double max_width, bool is_stroke) {
  if (!isfinite(x) || !isfinite(y)) {
    return;
  }
  if (has_max_width && (!isfinite(max_width) || max_width <= 0.0)) {
    return;
  }

  const BLFontCore* font = ensure_font_resolved(ctx);
  shaped_text_t shaped;
  shape_text_run(font, ctx->text_state.letter_spacing_px, text, &shaped);
  if (bl_glyph_buffer_get_size(&shaped.gb) == 0) {
    bl_glyph_buffer_destroy(&shaped.gb);
    return;
  }

  BLPoint offset = compute_text_alignment_offset(
      &ctx->text_state, &shaped.text_metrics, &shaped.font_metrics);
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
  draw_with_clip_mask(ctx, op_draw_text, &args);

  bl_glyph_buffer_destroy(&shaped.gb);
}

void ContextFillText(Context* ctx, const char* text, double x, double y,
                     bool has_max_width, double max_width) {
  render_text(ctx, text, x, y, has_max_width, max_width, false);
}

void ContextStrokeText(Context* ctx, const char* text, double x, double y,
                       bool has_max_width, double max_width) {
  render_text(ctx, text, x, y, has_max_width, max_width, true);
}

TextMetrics ContextMeasureText(Context* ctx, const char* text) {
  const BLFontCore* font = ensure_font_resolved(ctx);
  shaped_text_t shaped;
  shape_text_run(font, ctx->text_state.letter_spacing_px, text, &shaped);
  const BLFontMetrics* fm = &shaped.font_metrics;
  const BLTextMetrics* tm = &shaped.text_metrics;
  BLPoint offset = compute_text_alignment_offset(&ctx->text_state, tm, fm);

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
void ContextDrawImageSub(Context* ctx, const BLImageCore* image,
                         const BLRect* dst, const BLRectI* src) {
  if (image == nullptr || bl_image_is_empty(image) || dst->w <= 0.0 ||
      dst->h <= 0.0 || src->w <= 0 || src->h <= 0) {
    return;
  }
  draw_image_args_t args = {image, *dst, *src};
  draw_with_clip_mask(ctx, op_draw_image, &args);
}

void ContextDrawImageRect(Context* ctx, const BLImageCore* image,
                          const BLRect* dst) {
  BLImageData data;
  if (image == nullptr || bl_image_get_data(image, &data) != BL_SUCCESS ||
      data.size.w <= 0 || data.size.h <= 0) {
    return;
  }
  BLRectI src = {0, 0, data.size.w, data.size.h};
  ContextDrawImageSub(ctx, image, dst, &src);
}

void ContextDrawImageXy(Context* ctx, const BLImageCore* image, double dx,
                        double dy) {
  BLImageData data;
  if (image == nullptr || bl_image_get_data(image, &data) != BL_SUCCESS ||
      data.size.w <= 0 || data.size.h <= 0) {
    return;
  }
  BLRect dst = {dx, dy, static_cast<double>(data.size.w),
                static_cast<double>(data.size.h)};
  BLRectI src = {0, 0, data.size.w, data.size.h};
  ContextDrawImageSub(ctx, image, &dst, &src);
}

ImageData ContextGetImageData(Context* ctx, int sx, int sy, int sw, int sh) {
  ImageData out = {sw, sh, nullptr, 0};
  if (ctx == nullptr) {
    return out;
  }
  qps::RenderCtxHandle ref = {
      &ctx->context, ctx->canvas != nullptr ? &ctx->canvas->surface : nullptr};
  qps::OwnedBuf<uint8_t> pixels;
  size_t len = 0;
  qps::Status err = qps::ContextGetImageData(ref, sx, sy, sw, sh, pixels, len);
  if (err == qps::kOk) {
    out.data = pixels.release();
    out.data_len = len;
  }
  return out;
}

void ContextPutImageData(Context* ctx, const ImageData* data, int dx, int dy,
                         const BLRectI* dirty_rect) {
  if (ctx == nullptr || data == nullptr || dirty_rect == nullptr) {
    return;
  }
  qps::RenderCtxHandle ref = {
      &ctx->context, ctx->canvas != nullptr ? &ctx->canvas->surface : nullptr};
  qps::PixelData pd = {data->width, data->height, data->data, data->data_len};
  qps::RectI rect = {dirty_rect->x, dirty_rect->y, dirty_rect->w,
                     dirty_rect->h};
  qps::ContextPutImageData(ref, pd, dx, dy, rect);
}

/* --- Properties --- */

bool ContextGetImageSmoothingEnabled(const Context* ctx) {
  return ctx->image_smoothing_enabled;
}

void ContextSetImageSmoothingEnabled(Context* ctx, bool enabled) {
  ctx->image_smoothing_enabled = enabled;
  bl_context_set_hint(
      &ctx->context, BL_CONTEXT_HINT_PATTERN_QUALITY,
      enabled ? BL_PATTERN_QUALITY_BILINEAR : BL_PATTERN_QUALITY_NEAREST);
}

void ContextSetLineDash(Context* ctx, const double* segments, size_t count) {
  if (ctx == nullptr) {
    return;
  }
  qps::RenderCtxHandle ref = {
      &ctx->context, ctx->canvas != nullptr ? &ctx->canvas->surface : nullptr};
  qps::ContextSetLineDash(ref, segments, count);
}

double* ContextGetLineDash(const Context* ctx, size_t* out_count) {
  if (out_count != nullptr) {
    *out_count = 0;
  }
  if (ctx == nullptr) {
    return nullptr;
  }
  qps::RenderCtxHandle ref = {const_cast<BLContextCore*>(&ctx->context),
                              nullptr};
  qps::OwnedBuf<double> segs;
  size_t count = 0;
  qps::Status err = qps::ContextGetLineDash(ref, segs, count);
  if (err != qps::kOk) {
    return nullptr;
  }
  if (out_count != nullptr) {
    *out_count = count;
  }
  return segs.release();
}

double ContextGetLineDashOffset(const Context* ctx) {
  return bl_context_get_stroke_dash_offset(&ctx->context);
}

void ContextSetLineDashOffset(Context* ctx, double offset) {
  if (isfinite(offset)) {
    bl_context_set_stroke_dash_offset(&ctx->context, offset);
  }
}

double ContextGetLineWidth(const Context* ctx) {
  return bl_context_get_stroke_width(&ctx->context);
}

void ContextSetLineWidth(Context* ctx, double width) {
  if (isfinite(width) && width > 0.0) {
    bl_context_set_stroke_width(&ctx->context, width);
  }
}

const char* ContextGetLineCap(const Context* ctx) {
  switch (
      bl_context_get_stroke_cap(&ctx->context, BL_STROKE_CAP_POSITION_START)) {
    case BL_STROKE_CAP_ROUND:
      return "round";
    case BL_STROKE_CAP_SQUARE:
      return "square";
    default:
      return "butt";
  }
}

void ContextSetLineCap(Context* ctx, const char* cap) {
  if (cap == nullptr) return;
  if (strcmp(cap, "butt") == 0) {
    bl_context_set_stroke_caps(&ctx->context, BL_STROKE_CAP_BUTT);
  } else if (strcmp(cap, "round") == 0) {
    bl_context_set_stroke_caps(&ctx->context, BL_STROKE_CAP_ROUND);
  } else if (strcmp(cap, "square") == 0) {
    bl_context_set_stroke_caps(&ctx->context, BL_STROKE_CAP_SQUARE);
  }
}

const char* ContextGetLineJoin(const Context* ctx) {
  switch (bl_context_get_stroke_join(&ctx->context)) {
    case BL_STROKE_JOIN_ROUND:
      return "round";
    case BL_STROKE_JOIN_BEVEL:
      return "bevel";
    default:
      return "miter";
  }
}

void ContextSetLineJoin(Context* ctx, const char* join) {
  if (join == nullptr) return;
  if (strcmp(join, "round") == 0) {
    bl_context_set_stroke_join(&ctx->context, BL_STROKE_JOIN_ROUND);
  } else if (strcmp(join, "bevel") == 0) {
    bl_context_set_stroke_join(&ctx->context, BL_STROKE_JOIN_BEVEL);
  } else if (strcmp(join, "miter") == 0) {
    bl_context_set_stroke_join(&ctx->context, BL_STROKE_JOIN_MITER_CLIP);
  }
}

double ContextGetMiterLimit(const Context* ctx) {
  return bl_context_get_stroke_miter_limit(&ctx->context);
}

void ContextSetMiterLimit(Context* ctx, double limit) {
  if (isfinite(limit) && limit > 0.0) {
    bl_context_set_stroke_miter_limit(&ctx->context, limit);
  }
}

double ContextGetGlobalAlpha(const Context* ctx) {
  return bl_context_get_global_alpha(&ctx->context);
}

void ContextSetGlobalAlpha(Context* ctx, double alpha) {
  if (isfinite(alpha) && alpha >= 0.0 && alpha <= 1.0) {
    bl_context_set_global_alpha(&ctx->context, alpha);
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
const char* ContextGetGlobalCompositeOperation(const Context* ctx) {
  BLCompOp op = bl_context_get_comp_op(&ctx->context);
  for (const auto& entry : kCompOps) {
    if (entry.op == op) {
      return entry.name;
    }
  }
  return "source-over";
}

void ContextSetGlobalCompositeOperation(Context* ctx, const char* op) {
  if (op == nullptr) {
    return;
  }
  for (const auto& entry : kCompOps) {
    if (strcmp(entry.name, op) == 0) {
      bl_context_set_comp_op(&ctx->context, entry.op);
      return;
    }
  }
}

const char* ContextGetFont(const Context* ctx) {
  return ctx->text_state.font_str;
}

void ContextSetFont(Context* ctx, const char* font) {
  if (font == nullptr || strcmp(font, ctx->text_state.font_str) == 0) {
    return;
  }

  font_cache_entry_t* cached = font_cache_find(ctx, font);
  if (cached != nullptr) {
    snprintf(ctx->text_state.font_str, sizeof(ctx->text_state.font_str), "%s",
             font);
    ctx->text_state.font_spec = cached->spec;
    bl_font_assign_weak(&ctx->text_state.font, &cached->font);
    ctx->text_state.font_valid = true;
    double spacing = 0.0;
    if (qps::TryParseCssLetterSpacing(ctx->text_state.letter_spacing_str,
                                      ctx->text_state.font_spec.size_px,
                                      spacing)) {
      ctx->text_state.letter_spacing_px = spacing;
    }
    return;
  }

  qps::ParsedFontSpec spec;
  if (!qps::TryParseCssFont(font, spec)) {
    return;
  }

  BLFontCore resolved;
  bl_font_init(&resolved);
  FontRegistryResolve(FontRegistryGet(), spec, resolved);

  snprintf(ctx->text_state.font_str, sizeof(ctx->text_state.font_str), "%s",
           font);
  ctx->text_state.font_spec = spec;
  bl_font_assign_weak(&ctx->text_state.font, &resolved);
  ctx->text_state.font_valid = true;

  font_cache_put(ctx, font, &spec, &resolved);
  bl_font_destroy(&resolved);

  double spacing = 0.0;
  if (qps::TryParseCssLetterSpacing(ctx->text_state.letter_spacing_str,
                                    ctx->text_state.font_spec.size_px,
                                    spacing)) {
    ctx->text_state.letter_spacing_px = spacing;
  }
}

const char* ContextGetTextAlign(const Context* ctx) {
  return ctx->text_state.text_align;
}

void ContextSetTextAlign(Context* ctx, const char* align) {
  if (align == nullptr) return;
  if (strcmp(align, "start") == 0 || strcmp(align, "end") == 0 ||
      strcmp(align, "left") == 0 || strcmp(align, "right") == 0 ||
      strcmp(align, "center") == 0) {
    snprintf(ctx->text_state.text_align, sizeof(ctx->text_state.text_align),
             "%s", align);
  }
}

const char* ContextGetTextBaseline(const Context* ctx) {
  return ctx->text_state.text_baseline;
}

void ContextSetTextBaseline(Context* ctx, const char* baseline) {
  if (baseline == nullptr) return;
  if (strcmp(baseline, "top") == 0 || strcmp(baseline, "hanging") == 0 ||
      strcmp(baseline, "middle") == 0 || strcmp(baseline, "alphabetic") == 0 ||
      strcmp(baseline, "ideographic") == 0 || strcmp(baseline, "bottom") == 0) {
    snprintf(ctx->text_state.text_baseline,
             sizeof(ctx->text_state.text_baseline), "%s", baseline);
  }
}

const char* ContextGetDirection(const Context* ctx) {
  return ctx->text_state.direction;
}

void ContextSetDirection(Context* ctx, const char* dir) {
  if (dir == nullptr) return;
  if (strcmp(dir, "ltr") == 0 || strcmp(dir, "rtl") == 0 ||
      strcmp(dir, "inherit") == 0) {
    snprintf(ctx->text_state.direction, sizeof(ctx->text_state.direction), "%s",
             dir);
  }
}

const char* ContextGetLetterSpacing(const Context* ctx) {
  return ctx->text_state.letter_spacing_str;
}

void ContextSetLetterSpacing(Context* ctx, const char* spacing) {
  if (spacing == nullptr) return;
  double px = 0.0;
  if (qps::TryParseCssLetterSpacing(spacing, ctx->text_state.font_spec.size_px,
                                    px)) {
    snprintf(ctx->text_state.letter_spacing_str,
             sizeof(ctx->text_state.letter_spacing_str), "%s", spacing);
    ctx->text_state.letter_spacing_px = px;
  }
}

}  // namespace qps
