#include <libquickps/canvas/base64.h>
#include <libquickps/canvas/context.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define QPS_PI 3.14159265358979323846
#define QPS_TWO_PI (2.0 * QPS_PI)

struct qps_canvas {
  int width;
  int height;
  BLImageCore surface;
  qps_context_t *active_context;
  qps_on_draw_fn on_draw;
  void *on_draw_user_data;
};

typedef struct {
  char font_str[256];
  qps_parsed_font_spec_t font_spec;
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
  char *key;
  qps_parsed_font_spec_t spec;
  BLFontCore font;
} font_cache_entry_t;

struct qps_context {
  qps_canvas_t *canvas;
  BLContextCore context;
  BLPathCore path;

  bool has_clip_mask;
  BLImageCore clip_mask;
  clip_entry_t *clip_stack;
  size_t clip_stack_len;
  size_t clip_stack_cap;

  text_state_t text_state;
  text_state_t *text_stack;
  size_t text_stack_len;
  size_t text_stack_cap;

  font_cache_entry_t *font_cache;
  size_t font_cache_len;
  size_t font_cache_cap;

  bool image_smoothing_enabled;
};

static bool bl_image_is_empty(const BLImageCore *img) {
  BLImageData data;
  if (bl_image_get_data(img, &data) != BL_SUCCESS) {
    return true;
  }
  return data.size.w <= 0 || data.size.h <= 0;
}

static void text_state_init(text_state_t *ts) {
  memset(ts, 0, sizeof(*ts));
  memcpy(ts->font_str, "10px sans-serif", sizeof("10px sans-serif"));
  qps_parsed_font_spec_init_default(&ts->font_spec);
  bl_font_init(&ts->font);
  ts->font_valid = false;
  memcpy(ts->text_align, "start", sizeof("start"));
  memcpy(ts->text_baseline, "alphabetic", sizeof("alphabetic"));
  memcpy(ts->direction, "ltr", sizeof("ltr"));
  memcpy(ts->letter_spacing_str, "0px", sizeof("0px"));
  ts->letter_spacing_px = 0.0;
}

static void text_state_copy(text_state_t *dst, const text_state_t *src) {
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

static void text_state_destroy(text_state_t *ts) {
  bl_font_destroy(&ts->font);
  ts->font_valid = false;
}

static BLFillRule parse_fill_rule(const char *fill_rule) {
  if (fill_rule != NULL && strcmp(fill_rule, "evenodd") == 0) {
    return BL_FILL_RULE_EVEN_ODD;
  }
  return BL_FILL_RULE_NON_ZERO;
}

static BLExtendMode parse_extend_mode(const char *repetition) {
  if (repetition == NULL) {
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

static void context_clear_stacks(qps_context_t *ctx) {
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

typedef void (*draw_op_fn)(BLContextCore *bl_ctx, void *user_data);

static void draw_with_clip_mask(qps_context_t *ctx, draw_op_fn fn,
                                void *user_data) {
  if (!ctx->has_clip_mask) {
    fn(&ctx->context, user_data);
    return;
  }

  BLSize target_size = {0.0, 0.0};
  bl_context_get_target_size(&ctx->context, &target_size);
  int w = (int)target_size.w;
  int h = (int)target_size.h;
  if (w <= 0 || h <= 0) {
    return;
  }

  BLImageCore layer;
  bl_image_init_as(&layer, w, h, BL_FORMAT_PRGB32);

  BLContextCore layer_ctx;
  bl_context_init_as(&layer_ctx, &layer, NULL);
  bl_context_clear_all(&layer_ctx);

  BLContextHints hints;
  bl_context_get_hints(&ctx->context, &hints);
  bl_context_set_hints(&layer_ctx, &hints);
  bl_context_set_global_alpha(&layer_ctx,
                              bl_context_get_global_alpha(&ctx->context));
  bl_context_set_fill_rule(&layer_ctx, bl_context_get_fill_rule(&ctx->context));

  BLStrokeOptionsCore stroke_opts;
  bl_stroke_options_init(&stroke_opts);
  bl_context_get_stroke_options(&ctx->context, &stroke_opts);
  bl_context_set_stroke_options(&layer_ctx, &stroke_opts);
  bl_stroke_options_destroy(&stroke_opts);

  BLVarCore fill_style;
  bl_var_init_null(&fill_style);
  bl_context_get_fill_style(&ctx->context, &fill_style);
  bl_context_set_fill_style(&layer_ctx, &fill_style);
  bl_var_destroy(&fill_style);
  bl_context_set_fill_alpha(&layer_ctx,
                            bl_context_get_fill_alpha(&ctx->context));

  BLVarCore stroke_style;
  bl_var_init_null(&stroke_style);
  bl_context_get_stroke_style(&ctx->context, &stroke_style);
  bl_context_set_stroke_style(&layer_ctx, &stroke_style);
  bl_var_destroy(&stroke_style);
  bl_context_set_stroke_alpha(&layer_ctx,
                              bl_context_get_stroke_alpha(&ctx->context));

  BLMatrix2D user_tx;
  bl_context_get_user_transform(&ctx->context, &user_tx);
  bl_context_apply_transform_op(&layer_ctx, BL_TRANSFORM_OP_ASSIGN, &user_tx);

  fn(&layer_ctx, user_data);

  bl_context_apply_transform_op(&layer_ctx, BL_TRANSFORM_OP_RESET, NULL);
  bl_context_set_comp_op(&layer_ctx, BL_COMP_OP_DST_IN);
  BLPointI zero = {0, 0};
  bl_context_blit_image_i(&layer_ctx, &zero, &ctx->clip_mask, NULL);
  bl_context_end(&layer_ctx);
  bl_context_destroy(&layer_ctx);

  bl_context_save(&ctx->context, NULL);
  bl_context_apply_transform_op(&ctx->context, BL_TRANSFORM_OP_RESET, NULL);
  bl_context_set_global_alpha(&ctx->context, 1.0);
  bl_context_blit_image_i(&ctx->context, &zero, &layer, NULL);
  bl_context_restore(&ctx->context, NULL);

  bl_image_destroy(&layer);
}

/* --- Canvas implementation --- */

qps_canvas_t *qps_canvas_create(int width, int height) {
  if (width > QPS_MAX_CANVAS_DIM || height > QPS_MAX_CANVAS_DIM) {
    return NULL;
  }
  qps_canvas_t *canvas = (qps_canvas_t *)calloc(1, sizeof(qps_canvas_t));
  if (canvas == NULL) {
    return NULL;
  }
  canvas->width = width;
  canvas->height = height;
  bl_image_init(&canvas->surface);
  if (width > 0 && height > 0) {
    if (bl_image_create(&canvas->surface, width, height, BL_FORMAT_PRGB32) !=
        BL_SUCCESS) {
      bl_image_destroy(&canvas->surface);
      free(canvas);
      return NULL;
    }
    BLContextCore tmp;
    bl_context_init_as(&tmp, &canvas->surface, NULL);
    bl_context_clear_all(&tmp);
    bl_context_end(&tmp);
    bl_context_destroy(&tmp);
  }
  return canvas;
}

void qps_canvas_destroy(qps_canvas_t *canvas) {
  if (canvas == NULL) {
    return;
  }
  if (canvas->active_context != NULL) {
    qps_context_detach_canvas(canvas->active_context);
    canvas->active_context = NULL;
  }
  bl_image_destroy(&canvas->surface);
  free(canvas);
}

BLImageCore *qps_canvas_surface(qps_canvas_t *canvas) {
  return &canvas->surface;
}

const BLImageCore *qps_canvas_surface_const(const qps_canvas_t *canvas) {
  return &canvas->surface;
}

int qps_canvas_width(const qps_canvas_t *canvas) { return canvas->width; }

int qps_canvas_height(const qps_canvas_t *canvas) { return canvas->height; }

static void canvas_resize(qps_canvas_t *canvas) {
  if (canvas->width > 0 && canvas->height > 0) {
    bl_image_create(&canvas->surface, canvas->width, canvas->height,
                    BL_FORMAT_PRGB32);
    BLContextCore tmp;
    bl_context_init_as(&tmp, &canvas->surface, NULL);
    bl_context_clear_all(&tmp);
    bl_context_end(&tmp);
    bl_context_destroy(&tmp);
  } else {
    bl_image_reset(&canvas->surface);
  }
  if (canvas->active_context != NULL) {
    qps_context_rebind(canvas->active_context);
  }
}

void qps_canvas_set_width(qps_canvas_t *canvas, int width) {
  if (canvas->width == width) {
    return;
  }
  canvas->width = width < 0 ? 0 : width;
  canvas_resize(canvas);
}

void qps_canvas_set_height(qps_canvas_t *canvas, int height) {
  if (canvas->height == height) {
    return;
  }
  canvas->height = height < 0 ? 0 : height;
  canvas_resize(canvas);
}

const char *qps_canvas_get_attribute(const qps_canvas_t *canvas,
                                     const char *attr) {
  (void)canvas;
  (void)attr;
  return "nope";
}

bool qps_canvas_has_attribute(const qps_canvas_t *canvas, const char *attr) {
  (void)canvas;
  (void)attr;
  return false;
}

bool qps_canvas_write(const qps_canvas_t *canvas, const char *path) {
  if (canvas == NULL || path == NULL) {
    return false;
  }
  return bl_image_write_to_file(&canvas->surface, path, NULL) == BL_SUCCESS;
}

char *qps_canvas_to_data_url(const qps_canvas_t *canvas, const char *type) {
  if (canvas == NULL || bl_image_is_empty(&canvas->surface)) {
    return strdup("data:image/png;base64,");
  }
  const char *codec_name = "PNG";
  const char *mime = "image/png";
  if (type != NULL) {
    if (strcmp(type, "image/jpeg") == 0 || strcmp(type, "image/jpg") == 0) {
      codec_name = "JPEG";
      mime = "image/jpeg";
    } else if (strcmp(type, "image/bmp") == 0) {
      codec_name = "BMP";
      mime = "image/bmp";
    }
  }

  BLImageCodecCore codec;
  bl_image_codec_init(&codec);
  if (bl_image_codec_find_by_name(&codec, codec_name, strlen(codec_name),
                                  NULL) != BL_SUCCESS) {
    bl_image_codec_find_by_name(&codec, "PNG", 3, NULL);
    mime = "image/png";
  }

  BLArrayCore buffer;
  bl_array_init(&buffer, BL_OBJECT_TYPE_ARRAY_UINT8);
  if (bl_image_write_to_data(&canvas->surface, &buffer, &codec) != BL_SUCCESS) {
    bl_array_destroy(&buffer);
    bl_image_codec_destroy(&codec);
    return strdup("");
  }

  const uint8_t *raw = (const uint8_t *)bl_array_get_data(&buffer);
  size_t raw_size = bl_array_get_size(&buffer);
  char *b64 = qps_base64_encode(raw, raw_size);

  bl_array_destroy(&buffer);
  bl_image_codec_destroy(&codec);

  if (b64 == NULL) {
    return strdup("");
  }

  size_t total = strlen("data:") + strlen(mime) + strlen(";base64,") +
                 strlen(b64) + 1u;
  char *out = (char *)malloc(total);
  if (out != NULL) {
    snprintf(out, total, "data:%s;base64,%s", mime, b64);
  }
  free(b64);
  return out;
}

void qps_canvas_set_on_draw(qps_canvas_t *canvas, qps_on_draw_fn fn,
                            void *user_data) {
  canvas->on_draw = fn;
  canvas->on_draw_user_data = user_data;
}

void qps_canvas_invoke_on_draw(qps_canvas_t *canvas) {
  if (canvas != NULL && canvas->on_draw != NULL) {
    canvas->on_draw(canvas, canvas->on_draw_user_data);
  }
}

/* --- Context2D implementation --- */

qps_context_t *qps_context_create(qps_canvas_t *canvas) {
  qps_context_t *ctx = (qps_context_t *)calloc(1, sizeof(qps_context_t));
  if (ctx == NULL) {
    return NULL;
  }
  ctx->canvas = canvas;
  bl_context_init(&ctx->context);
  bl_path_init(&ctx->path);
  text_state_init(&ctx->text_state);
  ctx->image_smoothing_enabled = true;

  if (canvas != NULL && !bl_image_is_empty(&canvas->surface)) {
    bl_context_begin(&ctx->context, &canvas->surface, NULL);
    BLRgba black = {0.0f, 0.0f, 0.0f, 1.0f};
    bl_context_set_fill_style_rgba(&ctx->context, &black);
    bl_context_set_stroke_style_rgba(&ctx->context, &black);
  }
  if (canvas != NULL) {
    canvas->active_context = ctx;
  }
  return ctx;
}

void qps_context_destroy(qps_context_t *ctx) {
  if (ctx == NULL) {
    return;
  }
  if (ctx->canvas != NULL) {
    if (ctx->canvas->active_context == ctx) {
      ctx->canvas->active_context = NULL;
    }
    ctx->canvas = NULL;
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
  /* Work around Blend2D rastercontext.cpp forgetting .dcast() on stroke_options dtor. */
  qps_context_set_line_dash(ctx, NULL, 0);
  bl_context_end(&ctx->context);
  bl_context_destroy(&ctx->context);
  free(ctx);
}

qps_canvas_t *qps_context_canvas(const qps_context_t *ctx) {
  return ctx->canvas;
}

void qps_context_detach_canvas(qps_context_t *ctx) { ctx->canvas = NULL; }

void qps_context_rebind(qps_context_t *ctx) {
  bl_context_end(&ctx->context);
  if (ctx->canvas != NULL && !bl_image_is_empty(&ctx->canvas->surface)) {
    bl_context_begin(&ctx->context, &ctx->canvas->surface, NULL);
    BLRgba black = {0.0f, 0.0f, 0.0f, 1.0f};
    bl_context_set_fill_style_rgba(&ctx->context, &black);
    bl_context_set_stroke_style_rgba(&ctx->context, &black);
  }
  bl_path_clear(&ctx->path);
  context_clear_stacks(ctx);
  text_state_destroy(&ctx->text_state);
  text_state_init(&ctx->text_state);
}

BLContextCore *qps_context_bl(qps_context_t *ctx) { return &ctx->context; }

bool qps_context_save(qps_context_t *ctx) {
  if (ctx->clip_stack_len >= QPS_MAX_SAVE_DEPTH) {
    return false;
  }
  if (ctx->clip_stack_len == ctx->clip_stack_cap) {
    size_t new_cap = ctx->clip_stack_cap == 0 ? 16u : ctx->clip_stack_cap * 2u;
    if (new_cap > QPS_MAX_SAVE_DEPTH) {
      new_cap = QPS_MAX_SAVE_DEPTH;
    }
    clip_entry_t *new_clip = (clip_entry_t *)realloc(
        ctx->clip_stack, new_cap * sizeof(clip_entry_t));
    if (new_clip == NULL) {
      return false;
    }
    ctx->clip_stack = new_clip;
    ctx->clip_stack_cap = new_cap;
  }
  if (ctx->text_stack_len == ctx->text_stack_cap) {
    size_t new_cap = ctx->text_stack_cap == 0 ? 16u : ctx->text_stack_cap * 2u;
    if (new_cap > QPS_MAX_SAVE_DEPTH) {
      new_cap = QPS_MAX_SAVE_DEPTH;
    }
    text_state_t *new_text = (text_state_t *)realloc(
        ctx->text_stack, new_cap * sizeof(text_state_t));
    if (new_text == NULL) {
      return false;
    }
    ctx->text_stack = new_text;
    ctx->text_stack_cap = new_cap;
  }

  clip_entry_t *ce = &ctx->clip_stack[ctx->clip_stack_len++];
  ce->has_mask = ctx->has_clip_mask;
  if (ctx->has_clip_mask) {
    bl_image_init_weak(&ce->mask, &ctx->clip_mask);
  }

  text_state_t *ts = &ctx->text_stack[ctx->text_stack_len++];
  bl_font_init(&ts->font);
  text_state_copy(ts, &ctx->text_state);

  bl_context_save(&ctx->context, NULL);
  return true;
}

void qps_context_restore(qps_context_t *ctx) {
  if (ctx->clip_stack_len > 0) {
    clip_entry_t *ce = &ctx->clip_stack[--ctx->clip_stack_len];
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
    text_state_t *ts = &ctx->text_stack[--ctx->text_stack_len];
    text_state_copy(&ctx->text_state, ts);
    text_state_destroy(ts);
  }
  bl_context_restore(&ctx->context, NULL);
}

void qps_context_scale(qps_context_t *ctx, double x, double y) {
  double params[2] = {x, y};
  bl_context_apply_transform_op(&ctx->context, BL_TRANSFORM_OP_SCALE, params);
}

void qps_context_rotate(qps_context_t *ctx, double angle) {
  bl_context_apply_transform_op(&ctx->context, BL_TRANSFORM_OP_ROTATE, &angle);
}

void qps_context_translate(qps_context_t *ctx, double x, double y) {
  double params[2] = {x, y};
  bl_context_apply_transform_op(&ctx->context, BL_TRANSFORM_OP_TRANSLATE,
                                params);
}

void qps_context_transform(qps_context_t *ctx, double a, double b, double c,
                           double d, double e, double f) {
  BLMatrix2D m = {{{a, b, c, d, e, f}}};
  bl_context_apply_transform_op(&ctx->context, BL_TRANSFORM_OP_TRANSFORM, &m);
}

void qps_context_set_transform(qps_context_t *ctx, double a, double b, double c,
                               double d, double e, double f) {
  BLMatrix2D m = {{{a, b, c, d, e, f}}};
  bl_context_apply_transform_op(&ctx->context, BL_TRANSFORM_OP_ASSIGN, &m);
}

void qps_context_create_linear_gradient(qps_context_t *ctx, double x0,
                                        double y0, double x1, double y1,
                                        qps_style_t *out_style) {
  (void)ctx;
  BLLinearGradientValues vals = {x0, y0, x1, y1};
  BLGradientCore grad;
  bl_gradient_init_as(&grad, BL_GRADIENT_TYPE_LINEAR, &vals, BL_EXTEND_MODE_PAD,
                      NULL, 0, NULL);
  qps_style_init_gradient(out_style, &grad);
  bl_gradient_destroy(&grad);
}

void qps_context_create_radial_gradient(qps_context_t *ctx, double x0,
                                        double y0, double r0, double x1,
                                        double y1, double r1,
                                        qps_style_t *out_style) {
  (void)ctx;
  BLRadialGradientValues vals = {x1, y1, x0, y0, r1, r0};
  BLGradientCore grad;
  bl_gradient_init_as(&grad, BL_GRADIENT_TYPE_RADIAL, &vals, BL_EXTEND_MODE_PAD,
                      NULL, 0, NULL);
  qps_style_init_gradient(out_style, &grad);
  bl_gradient_destroy(&grad);
}

void qps_context_create_pattern(qps_context_t *ctx, const qps_canvas_t *image,
                                const char *repetition,
                                qps_style_t *out_style) {
  (void)ctx;
  BLPatternCore pat;
  bl_pattern_init_as(&pat, &image->surface, NULL, parse_extend_mode(repetition),
                     NULL);
  qps_style_init_pattern(out_style, &pat);
  bl_pattern_destroy(&pat);
}

void qps_context_clear_rect(qps_context_t *ctx, double x, double y, double w,
                            double h) {
  BLRect rect = {x, y, w, h};
  if (!ctx->has_clip_mask) {
    bl_context_clear_rect_d(&ctx->context, &rect);
    return;
  }

  BLSize target_size = {0.0, 0.0};
  bl_context_get_target_size(&ctx->context, &target_size);
  int tw = (int)target_size.w;
  int th = (int)target_size.h;
  if (tw <= 0 || th <= 0) {
    return;
  }

  BLImageCore layer;
  bl_image_init_as(&layer, tw, th, BL_FORMAT_PRGB32);
  BLContextCore layer_ctx;
  bl_context_init_as(&layer_ctx, &layer, NULL);
  bl_context_clear_all(&layer_ctx);

  BLMatrix2D user_tx;
  bl_context_get_user_transform(&ctx->context, &user_tx);
  bl_context_apply_transform_op(&layer_ctx, BL_TRANSFORM_OP_ASSIGN, &user_tx);
  bl_context_set_fill_style_rgba32(&layer_ctx, 0xFFFFFFFFu);
  bl_context_fill_rect_d(&layer_ctx, &rect);
  bl_context_apply_transform_op(&layer_ctx, BL_TRANSFORM_OP_RESET, NULL);
  bl_context_set_comp_op(&layer_ctx, BL_COMP_OP_DST_IN);
  BLPointI zero = {0, 0};
  bl_context_blit_image_i(&layer_ctx, &zero, &ctx->clip_mask, NULL);
  bl_context_end(&layer_ctx);
  bl_context_destroy(&layer_ctx);

  bl_context_save(&ctx->context, NULL);
  bl_context_apply_transform_op(&ctx->context, BL_TRANSFORM_OP_RESET, NULL);
  bl_context_set_comp_op(&ctx->context, BL_COMP_OP_DST_OUT);
  bl_context_blit_image_i(&ctx->context, &zero, &layer, NULL);
  bl_context_restore(&ctx->context, NULL);

  bl_image_destroy(&layer);
}

static void op_fill_rect(BLContextCore *c, void *ud) {
  bl_context_fill_rect_d(c, (const BLRect *)ud);
}

static void op_stroke_rect(BLContextCore *c, void *ud) {
  bl_context_stroke_rect_d(c, (const BLRect *)ud);
}

void qps_context_fill_rect(qps_context_t *ctx, double x, double y, double w,
                           double h) {
  if (w == 0.0 || h == 0.0) {
    return;
  }
  BLRect r = {x, y, w, h};
  draw_with_clip_mask(ctx, op_fill_rect, &r);
}

void qps_context_stroke_rect(qps_context_t *ctx, double x, double y, double w,
                             double h) {
  if (w == 0.0 || h == 0.0) {
    return;
  }
  BLRect r = {x, y, w, h};
  draw_with_clip_mask(ctx, op_stroke_rect, &r);
}

void qps_context_begin_path(qps_context_t *ctx) { bl_path_clear(&ctx->path); }

void qps_context_close_path(qps_context_t *ctx) { bl_path_close(&ctx->path); }

void qps_context_move_to(qps_context_t *ctx, double x, double y) {
  bl_path_move_to(&ctx->path, x, y);
}

void qps_context_line_to(qps_context_t *ctx, double x, double y) {
  bl_path_line_to(&ctx->path, x, y);
}

void qps_context_quadratic_curve_to(qps_context_t *ctx, double cpx, double cpy,
                                    double x, double y) {
  bl_path_quad_to(&ctx->path, cpx, cpy, x, y);
}

void qps_context_bezier_curve_to(qps_context_t *ctx, double cp1x, double cp1y,
                                 double cp2x, double cp2y, double x, double y) {
  bl_path_cubic_to(&ctx->path, cp1x, cp1y, cp2x, cp2y, x, y);
}

bool qps_context_arc_to(qps_context_t *ctx, double x1, double y1, double x2,
                        double y2, double radius) {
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

void qps_context_rect(qps_context_t *ctx, double x, double y, double w,
                      double h) {
  BLRect r = {x, y, w, h};
  bl_path_add_rect_d(&ctx->path, &r, BL_GEOMETRY_DIRECTION_CW);
}

bool qps_context_arc(qps_context_t *ctx, double x, double y, double radius,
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

static void op_fill_path(BLContextCore *c, void *ud) {
  BLPoint origin = {0.0, 0.0};
  bl_context_fill_path_d(c, &origin, (const BLPathCore *)ud);
}

static void op_stroke_path(BLContextCore *c, void *ud) {
  BLPoint origin = {0.0, 0.0};
  bl_context_stroke_path_d(c, &origin, (const BLPathCore *)ud);
}

void qps_context_fill(qps_context_t *ctx, const char *fill_rule) {
  if (fill_rule != NULL) {
    bl_context_set_fill_rule(&ctx->context, parse_fill_rule(fill_rule));
  }
  draw_with_clip_mask(ctx, op_fill_path, &ctx->path);
}

void qps_context_stroke(qps_context_t *ctx) {
  draw_with_clip_mask(ctx, op_stroke_path, &ctx->path);
}

void qps_context_clip(qps_context_t *ctx, const char *fill_rule) {
  if (fill_rule != NULL) {
    bl_context_set_fill_rule(&ctx->context, parse_fill_rule(fill_rule));
  }
  BLSize target_size = {0.0, 0.0};
  bl_context_get_target_size(&ctx->context, &target_size);
  int w = (int)target_size.w;
  int h = (int)target_size.h;
  if (w <= 0 || h <= 0) {
    return;
  }

  BLImageCore new_mask;
  bl_image_init_as(&new_mask, w, h, BL_FORMAT_PRGB32);
  BLContextCore mask_ctx;
  bl_context_init_as(&mask_ctx, &new_mask, NULL);
  bl_context_clear_all(&mask_ctx);

  BLMatrix2D user_tx;
  bl_context_get_user_transform(&ctx->context, &user_tx);
  bl_context_apply_transform_op(&mask_ctx, BL_TRANSFORM_OP_ASSIGN, &user_tx);
  bl_context_set_fill_rule(&mask_ctx, bl_context_get_fill_rule(&ctx->context));
  bl_context_set_fill_style_rgba32(&mask_ctx, 0xFFFFFFFFu);

  BLPoint origin = {0.0, 0.0};
  bl_context_fill_path_d(&mask_ctx, &origin, &ctx->path);

  if (ctx->has_clip_mask) {
    bl_context_apply_transform_op(&mask_ctx, BL_TRANSFORM_OP_RESET, NULL);
    bl_context_set_comp_op(&mask_ctx, BL_COMP_OP_DST_IN);
    BLPointI zero = {0, 0};
    bl_context_blit_image_i(&mask_ctx, &zero, &ctx->clip_mask, NULL);
    bl_image_destroy(&ctx->clip_mask);
  }
  bl_context_end(&mask_ctx);
  bl_context_destroy(&mask_ctx);

  bl_image_init_move(&ctx->clip_mask, &new_mask);
  ctx->has_clip_mask = true;
}

bool qps_context_is_point_in_path(qps_context_t *ctx, double x, double y,
                                  const char *fill_rule) {
  if (fill_rule != NULL) {
    bl_context_set_fill_rule(&ctx->context, parse_fill_rule(fill_rule));
  }
  BLPoint pt = {x, y};
  return bl_path_hit_test(&ctx->path, &pt,
                          bl_context_get_fill_rule(&ctx->context)) ==
         BL_HIT_TEST_IN;
}

/* --- Styles --- */

static void var_to_style(BLVarCore *var, qps_style_t *out_style) {
  BLObjectType type = bl_var_get_type(var);
  if (type == BL_OBJECT_TYPE_GRADIENT) {
    qps_style_init_gradient(out_style, (const BLGradientCore *)var);
    return;
  }
  if (type == BL_OBJECT_TYPE_PATTERN) {
    qps_style_init_pattern(out_style, (const BLPatternCore *)var);
    return;
  }
  BLRgba rgba = {0.0f, 0.0f, 0.0f, 1.0f};
  if (bl_var_to_rgba(var, &rgba) == BL_SUCCESS) {
    qps_color_t c = {rgba.r, rgba.g, rgba.b, rgba.a};
    qps_style_init_color(out_style, c);
    return;
  }
  qps_style_init_color(out_style, qps_color_create(0x000000FFu));
}

void qps_context_get_fill_style(const qps_context_t *ctx,
                                qps_style_t *out_style) {
  BLVarCore var;
  bl_var_init_null(&var);
  bl_context_get_fill_style(&ctx->context, &var);
  var_to_style(&var, out_style);
  bl_var_destroy(&var);
}

void qps_context_set_fill_style(qps_context_t *ctx, const qps_style_t *style) {
  switch (style->kind) {
    case QPS_STYLE_COLOR:
      qps_context_set_fill_color(ctx, style->u.color);
      break;
    case QPS_STYLE_GRADIENT:
      bl_context_set_fill_style(&ctx->context, &style->u.gradient);
      break;
    case QPS_STYLE_PATTERN:
      bl_context_set_fill_style(&ctx->context, &style->u.pattern);
      break;
  }
}

void qps_context_set_fill_color(qps_context_t *ctx, qps_color_t color) {
  BLRgba rgba = {color.r, color.g, color.b, color.a};
  bl_context_set_fill_style_rgba(&ctx->context, &rgba);
}

void qps_context_get_stroke_style(const qps_context_t *ctx,
                                  qps_style_t *out_style) {
  BLVarCore var;
  bl_var_init_null(&var);
  bl_context_get_stroke_style(&ctx->context, &var);
  var_to_style(&var, out_style);
  bl_var_destroy(&var);
}

void qps_context_set_stroke_style(qps_context_t *ctx,
                                  const qps_style_t *style) {
  switch (style->kind) {
    case QPS_STYLE_COLOR:
      qps_context_set_stroke_color(ctx, style->u.color);
      break;
    case QPS_STYLE_GRADIENT:
      bl_context_set_stroke_style(&ctx->context, &style->u.gradient);
      break;
    case QPS_STYLE_PATTERN:
      bl_context_set_stroke_style(&ctx->context, &style->u.pattern);
      break;
  }
}

void qps_context_set_stroke_color(qps_context_t *ctx, qps_color_t color) {
  BLRgba rgba = {color.r, color.g, color.b, color.a};
  bl_context_set_stroke_style_rgba(&ctx->context, &rgba);
}

/* --- Font cache & text --- */

static font_cache_entry_t *font_cache_find(qps_context_t *ctx,
                                           const char *key) {
  for (size_t i = 0; i < ctx->font_cache_len; i++) {
    if (strcmp(ctx->font_cache[i].key, key) == 0) {
      return &ctx->font_cache[i];
    }
  }
  return NULL;
}

static void font_cache_put(qps_context_t *ctx, const char *key,
                           const qps_parsed_font_spec_t *spec,
                           const BLFontCore *font) {
  if (ctx->font_cache_len == ctx->font_cache_cap) {
    size_t new_cap = ctx->font_cache_cap == 0 ? 16u : ctx->font_cache_cap * 2u;
    font_cache_entry_t *new_arr = (font_cache_entry_t *)realloc(
        ctx->font_cache, new_cap * sizeof(font_cache_entry_t));
    if (new_arr == NULL) {
      return;
    }
    ctx->font_cache = new_arr;
    ctx->font_cache_cap = new_cap;
  }
  font_cache_entry_t *e = &ctx->font_cache[ctx->font_cache_len++];
  e->key = strdup(key);
  e->spec = *spec;
  bl_font_init_weak(&e->font, font);
}

static const BLFontCore *ensure_font_resolved(qps_context_t *ctx) {
  if (!ctx->text_state.font_valid) {
    font_cache_entry_t *cached =
        font_cache_find(ctx, ctx->text_state.font_str);
    if (cached != NULL) {
      ctx->text_state.font_spec = cached->spec;
      bl_font_assign_weak(&ctx->text_state.font, &cached->font);
    } else {
      qps_font_registry_resolve(qps_font_registry_get(),
                                &ctx->text_state.font_spec,
                                &ctx->text_state.font);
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

static void shape_text_run(const BLFontCore *font, double letter_spacing_px,
                           const char *text, shaped_text_t *out) {
  memset(&out->text_metrics, 0, sizeof(out->text_metrics));
  memset(&out->font_metrics, 0, sizeof(out->font_metrics));
  bl_glyph_buffer_init(&out->gb);
  bl_font_get_metrics(font, &out->font_metrics);
  if (text == NULL || text[0] == '\0') {
    return;
  }

  bl_glyph_buffer_set_text(&out->gb, text, strlen(text), BL_TEXT_ENCODING_UTF8);
  bl_font_shape(font, &out->gb);

  BLFontMatrix fm;
  bl_font_get_matrix(font, &fm);
  size_t gb_size = bl_glyph_buffer_get_size(&out->gb);
  if (letter_spacing_px != 0.0 && gb_size > 0 && fm.m00 != 0.0) {
    int delta_design = (int)lround(letter_spacing_px / fm.m00);
    BLGlyphPlacement *placements =
        (BLGlyphPlacement *)bl_glyph_buffer_get_placement_data(&out->gb);
    if (placements != NULL) {
      for (size_t i = 0; i < gb_size; i++) {
        placements[i].advance.x += delta_design;
      }
    }
  }

  bl_font_get_text_metrics(font, &out->gb, &out->text_metrics);
}

static BLPoint compute_text_alignment_offset(const text_state_t *state,
                                             const BLTextMetrics *tm,
                                             const BLFontMetrics *fm) {
  const char *align = state->text_align;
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
  const char *baseline = state->text_baseline;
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
  const BLFontCore *font;
  const BLGlyphRun *glyph_run;
  double x;
  double y;
  BLPoint offset;
  double scale_x;
  bool is_stroke;
} draw_text_args_t;

static void op_draw_text(BLContextCore *c, void *ud) {
  const draw_text_args_t *a = (const draw_text_args_t *)ud;
  if (a->scale_x < 1.0) {
    bl_context_save(c, NULL);
    double tr[2] = {a->x, a->y};
    double sc[2] = {a->scale_x, 1.0};
    bl_context_apply_transform_op(c, BL_TRANSFORM_OP_TRANSLATE, tr);
    bl_context_apply_transform_op(c, BL_TRANSFORM_OP_SCALE, sc);
    if (a->is_stroke) {
      bl_context_stroke_glyph_run_d(c, &a->offset, a->font, a->glyph_run);
    } else {
      bl_context_fill_glyph_run_d(c, &a->offset, a->font, a->glyph_run);
    }
    bl_context_restore(c, NULL);
  } else {
    BLPoint pt = {a->x + a->offset.x, a->y + a->offset.y};
    if (a->is_stroke) {
      bl_context_stroke_glyph_run_d(c, &pt, a->font, a->glyph_run);
    } else {
      bl_context_fill_glyph_run_d(c, &pt, a->font, a->glyph_run);
    }
  }
}

static void render_text(qps_context_t *ctx, const char *text, double x,
                        double y, bool has_max_width, double max_width,
                        bool is_stroke) {
  if (!isfinite(x) || !isfinite(y)) {
    return;
  }
  if (has_max_width && (!isfinite(max_width) || max_width <= 0.0)) {
    return;
  }

  const BLFontCore *font = ensure_font_resolved(ctx);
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

void qps_context_fill_text(qps_context_t *ctx, const char *text, double x,
                           double y, bool has_max_width, double max_width) {
  render_text(ctx, text, x, y, has_max_width, max_width, false);
}

void qps_context_stroke_text(qps_context_t *ctx, const char *text, double x,
                             double y, bool has_max_width, double max_width) {
  render_text(ctx, text, x, y, has_max_width, max_width, true);
}

qps_text_metrics_t qps_context_measure_text(qps_context_t *ctx,
                                            const char *text) {
  const BLFontCore *font = ensure_font_resolved(ctx);
  shaped_text_t shaped;
  shape_text_run(font, ctx->text_state.letter_spacing_px, text, &shaped);
  const BLFontMetrics *fm = &shaped.font_metrics;
  const BLTextMetrics *tm = &shaped.text_metrics;
  BLPoint offset = compute_text_alignment_offset(&ctx->text_state, tm, fm);

  qps_text_metrics_t res;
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
  const BLImageCore *image;
  BLRect dst;
  BLRectI src;
} draw_image_args_t;

static void op_draw_image(BLContextCore *c, void *ud) {
  const draw_image_args_t *a = (const draw_image_args_t *)ud;
  bl_context_blit_scaled_image_d(c, &a->dst, a->image, &a->src);
}

void qps_context_draw_image_sub(qps_context_t *ctx, const BLImageCore *image,
                                const BLRect *dst, const BLRectI *src) {
  if (image == NULL || bl_image_is_empty(image) || dst->w <= 0.0 ||
      dst->h <= 0.0 || src->w <= 0 || src->h <= 0) {
    return;
  }
  draw_image_args_t args = {image, *dst, *src};
  draw_with_clip_mask(ctx, op_draw_image, &args);
}

void qps_context_draw_image_rect(qps_context_t *ctx, const BLImageCore *image,
                                 const BLRect *dst) {
  BLImageData data;
  if (image == NULL || bl_image_get_data(image, &data) != BL_SUCCESS ||
      data.size.w <= 0 || data.size.h <= 0) {
    return;
  }
  BLRectI src = {0, 0, data.size.w, data.size.h};
  qps_context_draw_image_sub(ctx, image, dst, &src);
}

void qps_context_draw_image_xy(qps_context_t *ctx, const BLImageCore *image,
                               double dx, double dy) {
  BLImageData data;
  if (image == NULL || bl_image_get_data(image, &data) != BL_SUCCESS ||
      data.size.w <= 0 || data.size.h <= 0) {
    return;
  }
  BLRect dst = {dx, dy, (double)data.size.w, (double)data.size.h};
  BLRectI src = {0, 0, data.size.w, data.size.h};
  qps_context_draw_image_sub(ctx, image, &dst, &src);
}

qps_image_data_t qps_context_get_image_data(qps_context_t *ctx, int sx, int sy,
                                            int sw, int sh) {
  qps_image_data_t result = {sw, sh, NULL, 0};
  if (sw <= 0 || sh <= 0) {
    return result;
  }
  size_t total = (size_t)sw * (size_t)sh * 4u;
  result.data = (uint8_t *)calloc(total, 1u);
  if (result.data == NULL) {
    return result;
  }
  result.data_len = total;

  if (ctx->canvas == NULL || bl_image_is_empty(&ctx->canvas->surface)) {
    return result;
  }

  bl_context_flush(&ctx->context, BL_CONTEXT_FLUSH_SYNC);

  BLImageData img_data;
  if (bl_image_get_data(&ctx->canvas->surface, &img_data) != BL_SUCCESS ||
      img_data.pixel_data == NULL) {
    return result;
  }

  for (int y = 0; y < sh; y++) {
    int64_t src_y = (int64_t)sy + (int64_t)y;
    for (int x = 0; x < sw; x++) {
      int64_t src_x = (int64_t)sx + (int64_t)x;
      size_t dst_idx = ((size_t)y * (size_t)sw + (size_t)x) * 4u;
      if (src_x < 0 || src_x >= img_data.size.w || src_y < 0 ||
          src_y >= img_data.size.h) {
        continue;
      }

      const uint8_t *row =
          (const uint8_t *)img_data.pixel_data + (ptrdiff_t)src_y * img_data.stride;
      uint32_t px;
      memcpy(&px, row + (size_t)src_x * 4u, sizeof(px));
      uint8_t a = (uint8_t)((px >> 24) & 0xFFu);
      uint8_t r = (uint8_t)((px >> 16) & 0xFFu);
      uint8_t g = (uint8_t)((px >> 8) & 0xFFu);
      uint8_t b = (uint8_t)(px & 0xFFu);

      if (a == 0) {
        /* already zeroed */
      } else if (a == 255) {
        result.data[dst_idx + 0] = r;
        result.data[dst_idx + 1] = g;
        result.data[dst_idx + 2] = b;
        result.data[dst_idx + 3] = 255;
      } else {
        result.data[dst_idx + 0] = (uint8_t)((r * 255u + a / 2u) / a);
        result.data[dst_idx + 1] = (uint8_t)((g * 255u + a / 2u) / a);
        result.data[dst_idx + 2] = (uint8_t)((b * 255u + a / 2u) / a);
        result.data[dst_idx + 3] = a;
      }
    }
  }
  return result;
}

void qps_context_put_image_data(qps_context_t *ctx,
                                const qps_image_data_t *data, int dx, int dy,
                                const BLRectI *dirty_rect) {
  if (ctx->canvas == NULL || bl_image_is_empty(&ctx->canvas->surface) ||
      data == NULL || data->data == NULL || data->width <= 0 ||
      data->height <= 0) {
    return;
  }

  bl_context_flush(&ctx->context, BL_CONTEXT_FLUSH_SYNC);

  BLImageData img_data;
  if (bl_image_make_mutable(&ctx->canvas->surface, &img_data) != BL_SUCCESS ||
      img_data.pixel_data == NULL) {
    return;
  }

  int start_x = dirty_rect->x > 0 ? dirty_rect->x : 0;
  int start_y = dirty_rect->y > 0 ? dirty_rect->y : 0;
  int64_t raw_end_x = (int64_t)dirty_rect->x + (int64_t)dirty_rect->w;
  int64_t raw_end_y = (int64_t)dirty_rect->y + (int64_t)dirty_rect->h;
  int end_x = raw_end_x > data->width ? data->width
              : (raw_end_x < 0 ? 0 : (int)raw_end_x);
  int end_y = raw_end_y > data->height ? data->height
              : (raw_end_y < 0 ? 0 : (int)raw_end_y);

  for (int y = start_y; y < end_y; y++) {
    int64_t target_y = (int64_t)dy + (int64_t)y;
    if (target_y < 0 || target_y >= img_data.size.h) {
      continue;
    }
    uint8_t *row =
        (uint8_t *)img_data.pixel_data + (ptrdiff_t)target_y * img_data.stride;
    for (int x = start_x; x < end_x; x++) {
      int64_t target_x = (int64_t)dx + (int64_t)x;
      if (target_x < 0 || target_x >= img_data.size.w) {
        continue;
      }
      size_t src_idx = ((size_t)y * (size_t)data->width + (size_t)x) * 4u;
      if (src_idx + 3u >= data->data_len) {
        continue;
      }

      uint8_t r = data->data[src_idx + 0];
      uint8_t g = data->data[src_idx + 1];
      uint8_t b = data->data[src_idx + 2];
      uint8_t a = data->data[src_idx + 3];

      uint32_t px;
      if (a == 0) {
        px = 0;
      } else if (a == 255) {
        px = (255u << 24) | ((uint32_t)r << 16) | ((uint32_t)g << 8) |
             (uint32_t)b;
      } else {
        uint32_t pr = ((uint32_t)r * a + 127u) / 255u;
        uint32_t pg = ((uint32_t)g * a + 127u) / 255u;
        uint32_t pb = ((uint32_t)b * a + 127u) / 255u;
        px = ((uint32_t)a << 24) | (pr << 16) | (pg << 8) | pb;
      }
      memcpy(row + (size_t)target_x * 4u, &px, sizeof(px));
    }
  }
}

/* --- Properties --- */

bool qps_context_get_image_smoothing_enabled(const qps_context_t *ctx) {
  return ctx->image_smoothing_enabled;
}

void qps_context_set_image_smoothing_enabled(qps_context_t *ctx, bool enabled) {
  ctx->image_smoothing_enabled = enabled;
  bl_context_set_hint(&ctx->context, BL_CONTEXT_HINT_PATTERN_QUALITY,
                      enabled ? BL_PATTERN_QUALITY_BILINEAR
                              : BL_PATTERN_QUALITY_NEAREST);
}

void qps_context_set_line_dash(qps_context_t *ctx, const double *segments,
                               size_t count) {
  for (size_t i = 0; i < count; i++) {
    if (!isfinite(segments[i]) || segments[i] < 0.0) {
      return;
    }
  }
  BLArrayCore dash;
  bl_array_init(&dash, BL_OBJECT_TYPE_ARRAY_FLOAT64);
  if (count % 2u == 1u) {
    bl_array_reserve(&dash, count * 2u);
    bl_array_append_data(&dash, segments, count);
    bl_array_append_data(&dash, segments, count);
  } else if (count > 0) {
    bl_array_assign_data(&dash, segments, count);
  }
  bl_context_set_stroke_dash_array(&ctx->context, &dash);
  bl_array_destroy(&dash);
}

double *qps_context_get_line_dash(const qps_context_t *ctx, size_t *out_count) {
  *out_count = 0;
  BLArrayCore dash;
  bl_array_init(&dash, BL_OBJECT_TYPE_ARRAY_FLOAT64);
  bl_context_get_stroke_dash_array(&ctx->context, &dash);
  size_t n = bl_array_get_size(&dash);
  double *out = NULL;
  if (n > 0) {
    out = (double *)malloc(n * sizeof(double));
    if (out != NULL) {
      memcpy(out, bl_array_get_data(&dash), n * sizeof(double));
      *out_count = n;
    }
  }
  bl_array_destroy(&dash);
  return out;
}

double qps_context_get_line_dash_offset(const qps_context_t *ctx) {
  return bl_context_get_stroke_dash_offset(&ctx->context);
}

void qps_context_set_line_dash_offset(qps_context_t *ctx, double offset) {
  if (isfinite(offset)) {
    bl_context_set_stroke_dash_offset(&ctx->context, offset);
  }
}

double qps_context_get_line_width(const qps_context_t *ctx) {
  return bl_context_get_stroke_width(&ctx->context);
}

void qps_context_set_line_width(qps_context_t *ctx, double width) {
  if (isfinite(width) && width > 0.0) {
    bl_context_set_stroke_width(&ctx->context, width);
  }
}

const char *qps_context_get_line_cap(const qps_context_t *ctx) {
  switch (bl_context_get_stroke_cap(&ctx->context, BL_STROKE_CAP_POSITION_START)) {
    case BL_STROKE_CAP_ROUND:
      return "round";
    case BL_STROKE_CAP_SQUARE:
      return "square";
    default:
      return "butt";
  }
}

void qps_context_set_line_cap(qps_context_t *ctx, const char *cap) {
  if (cap == NULL) return;
  if (strcmp(cap, "butt") == 0) {
    bl_context_set_stroke_caps(&ctx->context, BL_STROKE_CAP_BUTT);
  } else if (strcmp(cap, "round") == 0) {
    bl_context_set_stroke_caps(&ctx->context, BL_STROKE_CAP_ROUND);
  } else if (strcmp(cap, "square") == 0) {
    bl_context_set_stroke_caps(&ctx->context, BL_STROKE_CAP_SQUARE);
  }
}

const char *qps_context_get_line_join(const qps_context_t *ctx) {
  switch (bl_context_get_stroke_join(&ctx->context)) {
    case BL_STROKE_JOIN_ROUND:
      return "round";
    case BL_STROKE_JOIN_BEVEL:
      return "bevel";
    default:
      return "miter";
  }
}

void qps_context_set_line_join(qps_context_t *ctx, const char *join) {
  if (join == NULL) return;
  if (strcmp(join, "round") == 0) {
    bl_context_set_stroke_join(&ctx->context, BL_STROKE_JOIN_ROUND);
  } else if (strcmp(join, "bevel") == 0) {
    bl_context_set_stroke_join(&ctx->context, BL_STROKE_JOIN_BEVEL);
  } else if (strcmp(join, "miter") == 0) {
    bl_context_set_stroke_join(&ctx->context, BL_STROKE_JOIN_MITER_CLIP);
  }
}

double qps_context_get_miter_limit(const qps_context_t *ctx) {
  return bl_context_get_stroke_miter_limit(&ctx->context);
}

void qps_context_set_miter_limit(qps_context_t *ctx, double limit) {
  if (isfinite(limit) && limit > 0.0) {
    bl_context_set_stroke_miter_limit(&ctx->context, limit);
  }
}

double qps_context_get_global_alpha(const qps_context_t *ctx) {
  return bl_context_get_global_alpha(&ctx->context);
}

void qps_context_set_global_alpha(qps_context_t *ctx, double alpha) {
  if (isfinite(alpha) && alpha >= 0.0 && alpha <= 1.0) {
    bl_context_set_global_alpha(&ctx->context, alpha);
  }
}

typedef struct {
  const char *name;
  BLCompOp op;
} comp_op_entry_t;

static const comp_op_entry_t kCompOps[] = {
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

const char *qps_context_get_global_composite_operation(
    const qps_context_t *ctx) {
  BLCompOp op = bl_context_get_comp_op(&ctx->context);
  for (size_t i = 0; i < sizeof(kCompOps) / sizeof(kCompOps[0]); i++) {
    if (kCompOps[i].op == op) {
      return kCompOps[i].name;
    }
  }
  return "source-over";
}

void qps_context_set_global_composite_operation(qps_context_t *ctx,
                                                const char *op) {
  if (op == NULL) return;
  for (size_t i = 0; i < sizeof(kCompOps) / sizeof(kCompOps[0]); i++) {
    if (strcmp(kCompOps[i].name, op) == 0) {
      bl_context_set_comp_op(&ctx->context, kCompOps[i].op);
      return;
    }
  }
}

const char *qps_context_get_font(const qps_context_t *ctx) {
  return ctx->text_state.font_str;
}

void qps_context_set_font(qps_context_t *ctx, const char *font) {
  if (font == NULL || strcmp(font, ctx->text_state.font_str) == 0) {
    return;
  }

  font_cache_entry_t *cached = font_cache_find(ctx, font);
  if (cached != NULL) {
    snprintf(ctx->text_state.font_str, sizeof(ctx->text_state.font_str), "%s",
             font);
    ctx->text_state.font_spec = cached->spec;
    bl_font_assign_weak(&ctx->text_state.font, &cached->font);
    ctx->text_state.font_valid = true;
    double spacing = 0.0;
    if (qps_try_parse_css_letter_spacing_cstr(
            ctx->text_state.letter_spacing_str,
            ctx->text_state.font_spec.size_px, &spacing)) {
      ctx->text_state.letter_spacing_px = spacing;
    }
    return;
  }

  qps_parsed_font_spec_t spec;
  if (!qps_try_parse_css_font_cstr(font, &spec)) {
    return;
  }

  BLFontCore resolved;
  bl_font_init(&resolved);
  qps_font_registry_resolve(qps_font_registry_get(), &spec, &resolved);

  snprintf(ctx->text_state.font_str, sizeof(ctx->text_state.font_str), "%s",
           font);
  ctx->text_state.font_spec = spec;
  bl_font_assign_weak(&ctx->text_state.font, &resolved);
  ctx->text_state.font_valid = true;

  font_cache_put(ctx, font, &spec, &resolved);
  bl_font_destroy(&resolved);

  double spacing = 0.0;
  if (qps_try_parse_css_letter_spacing_cstr(ctx->text_state.letter_spacing_str,
                                            ctx->text_state.font_spec.size_px,
                                            &spacing)) {
    ctx->text_state.letter_spacing_px = spacing;
  }
}

const char *qps_context_get_text_align(const qps_context_t *ctx) {
  return ctx->text_state.text_align;
}

void qps_context_set_text_align(qps_context_t *ctx, const char *align) {
  if (align == NULL) return;
  if (strcmp(align, "start") == 0 || strcmp(align, "end") == 0 ||
      strcmp(align, "left") == 0 || strcmp(align, "right") == 0 ||
      strcmp(align, "center") == 0) {
    snprintf(ctx->text_state.text_align, sizeof(ctx->text_state.text_align),
             "%s", align);
  }
}

const char *qps_context_get_text_baseline(const qps_context_t *ctx) {
  return ctx->text_state.text_baseline;
}

void qps_context_set_text_baseline(qps_context_t *ctx, const char *baseline) {
  if (baseline == NULL) return;
  if (strcmp(baseline, "top") == 0 || strcmp(baseline, "hanging") == 0 ||
      strcmp(baseline, "middle") == 0 || strcmp(baseline, "alphabetic") == 0 ||
      strcmp(baseline, "ideographic") == 0 || strcmp(baseline, "bottom") == 0) {
    snprintf(ctx->text_state.text_baseline,
             sizeof(ctx->text_state.text_baseline), "%s", baseline);
  }
}

const char *qps_context_get_direction(const qps_context_t *ctx) {
  return ctx->text_state.direction;
}

void qps_context_set_direction(qps_context_t *ctx, const char *dir) {
  if (dir == NULL) return;
  if (strcmp(dir, "ltr") == 0 || strcmp(dir, "rtl") == 0 ||
      strcmp(dir, "inherit") == 0) {
    snprintf(ctx->text_state.direction, sizeof(ctx->text_state.direction), "%s",
             dir);
  }
}

const char *qps_context_get_letter_spacing(const qps_context_t *ctx) {
  return ctx->text_state.letter_spacing_str;
}

void qps_context_set_letter_spacing(qps_context_t *ctx, const char *spacing) {
  if (spacing == NULL) return;
  double px = 0.0;
  if (qps_try_parse_css_letter_spacing_cstr(
          spacing, ctx->text_state.font_spec.size_px, &px)) {
    snprintf(ctx->text_state.letter_spacing_str,
             sizeof(ctx->text_state.letter_spacing_str), "%s", spacing);
    ctx->text_state.letter_spacing_px = px;
  }
}
