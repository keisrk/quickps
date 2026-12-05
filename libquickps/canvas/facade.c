#include <libquickps/canvas/facade.h>
#include <libquickps/logger.h>

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static JSClassID g_canvas_class_id = 0;
static JSClassID g_context2d_class_id = 0;
static JSClassID g_image_class_id = 0;
static JSClassID g_style_class_id = 0;

/* --- Helpers --- */

static uint32_t color_to_rgba32(qps_color_t c) {
  float r = c.r < 0.0f ? 0.0f : (c.r > 1.0f ? 1.0f : c.r);
  float g = c.g < 0.0f ? 0.0f : (c.g > 1.0f ? 1.0f : c.g);
  float b = c.b < 0.0f ? 0.0f : (c.b > 1.0f ? 1.0f : c.b);
  float a = c.a < 0.0f ? 0.0f : (c.a > 1.0f ? 1.0f : c.a);
  uint32_t ri = (uint32_t)(r * 255.0f + 0.5f);
  uint32_t gi = (uint32_t)(g * 255.0f + 0.5f);
  uint32_t bi = (uint32_t)(b * 255.0f + 0.5f);
  uint32_t ai = (uint32_t)(a * 255.0f + 0.5f);
  return (ai << 24) | (ri << 16) | (gi << 8) | bi;
}

/* --- CanvasStyle --- */

static void style_finalizer(JSRuntime *rt, JSValue val) {
  (void)rt;
  qps_style_t *style = (qps_style_t *)JS_GetOpaque(val, g_style_class_id);
  if (style != NULL) {
    qps_style_destroy(style);
    free(style);
  }
}

static void ensure_style_class(JSContext *ctx) {
  if (g_style_class_id == 0) {
    JS_NewClassID(&g_style_class_id);
  }
  JSRuntime *rt = JS_GetRuntime(ctx);
  if (!JS_IsRegisteredClass(rt, g_style_class_id)) {
    JSClassDef def = {0};
    def.class_name = "CanvasStyle";
    def.finalizer = style_finalizer;
    JS_NewClass(rt, g_style_class_id, &def);
  }
}

static JSValue js_style_add_color_stop(JSContext *ctx, JSValueConst this_val,
                                       int argc, JSValueConst *argv) {
  if (argc < 2) {
    return JS_ThrowTypeError(ctx, "addColorStop requires 2 arguments");
  }
  qps_style_t *style = (qps_style_t *)JS_GetOpaque2(ctx, this_val,
                                                    g_style_class_id);
  if (style == NULL) {
    return JS_EXCEPTION;
  }
  double offset = 0.0;
  if (JS_ToFloat64(ctx, &offset, argv[0]) != 0) {
    return JS_EXCEPTION;
  }
  const char *color_str = JS_ToCString(ctx, argv[1]);
  if (color_str == NULL) {
    return JS_EXCEPTION;
  }
  qps_color_t color;
  bool ok = qps_color_try_parse_cstr(color_str, &color);
  JS_FreeCString(ctx, color_str);
  if (!ok) {
    return JS_ThrowSyntaxError(ctx, "Invalid color string in addColorStop");
  }
  if (style->kind == QPS_STYLE_GRADIENT) {
    bl_gradient_add_stop_rgba32(&style->u.gradient, offset,
                                color_to_rgba32(color));
  }
  return JS_UNDEFINED;
}

static JSValue create_style_js_object(JSContext *ctx, const qps_style_t *src) {
  ensure_style_class(ctx);
  qps_style_t *style = (qps_style_t *)calloc(1, sizeof(qps_style_t));
  if (style == NULL) {
    return JS_ThrowOutOfMemory(ctx);
  }
  qps_style_init_copy(style, src);

  JSValue obj = JS_NewObjectClass(ctx, g_style_class_id);
  if (JS_IsException(obj)) {
    qps_style_destroy(style);
    free(style);
    return obj;
  }
  JS_SetOpaque(obj, style);
  if (style->kind == QPS_STYLE_GRADIENT) {
    JSValue fn =
        JS_NewCFunction(ctx, js_style_add_color_stop, "addColorStop", 2);
    JS_SetPropertyStr(ctx, obj, "addColorStop", fn);
  }
  return obj;
}

static JSValue style_to_js_value(JSContext *ctx, const qps_style_t *style) {
  if (style->kind == QPS_STYLE_COLOR) {
    uint32_t rgba32 = color_to_rgba32(style->u.color);
    uint32_t a = (rgba32 >> 24) & 0xFFu;
    uint32_t r = (rgba32 >> 16) & 0xFFu;
    uint32_t g = (rgba32 >> 8) & 0xFFu;
    uint32_t b = rgba32 & 0xFFu;
    char buf[64];
    if (a == 255u) {
      snprintf(buf, sizeof(buf), "#%02x%02x%02x", r, g, b);
    } else {
      snprintf(buf, sizeof(buf), "rgba(%u, %u, %u, %g)", r, g, b,
               (double)style->u.color.a);
    }
    return JS_NewString(ctx, buf);
  }
  return create_style_js_object(ctx, style);
}

/* --- Image JS class --- */

static void image_finalizer(JSRuntime *rt, JSValue val) {
  (void)rt;
  qps_image_t *img = (qps_image_t *)JS_GetOpaque(val, g_image_class_id);
  if (img != NULL) {
    qps_image_destroy(img);
  }
}

static JSValue js_image_ctor(JSContext *ctx, JSValueConst new_target, int argc,
                             JSValueConst *argv) {
  int32_t w = 0, h = 0;
  if (argc >= 1 && JS_ToInt32(ctx, &w, argv[0]) != 0) return JS_EXCEPTION;
  if (argc >= 2 && JS_ToInt32(ctx, &h, argv[1]) != 0) return JS_EXCEPTION;

  JSValue proto = JS_GetPropertyStr(ctx, new_target, "prototype");
  if (JS_IsException(proto)) return JS_EXCEPTION;
  JSValue obj = JS_NewObjectProtoClass(ctx, proto, g_image_class_id);
  JS_FreeValue(ctx, proto);
  if (JS_IsException(obj)) return JS_EXCEPTION;

  qps_image_t *img = qps_image_create(w, h);
  if (img == NULL) {
    JS_FreeValue(ctx, obj);
    return JS_ThrowOutOfMemory(ctx);
  }
  JS_SetOpaque(obj, img);
  return obj;
}

static JSValue js_image_get_src(JSContext *ctx, JSValueConst this_val) {
  qps_image_t *img =
      (qps_image_t *)JS_GetOpaque2(ctx, this_val, g_image_class_id);
  if (!img) return JS_EXCEPTION;
  return JS_NewString(ctx, qps_image_get_src(img));
}

static JSValue js_image_set_src(JSContext *ctx, JSValueConst this_val,
                                JSValueConst val) {
  qps_image_t *img =
      (qps_image_t *)JS_GetOpaque2(ctx, this_val, g_image_class_id);
  if (!img) return JS_EXCEPTION;
  const char *s = JS_ToCString(ctx, val);
  if (!s) return JS_EXCEPTION;
  qps_image_set_src(img, s);
  JS_FreeCString(ctx, s);
  return JS_UNDEFINED;
}

static JSValue js_image_get_width(JSContext *ctx, JSValueConst this_val) {
  qps_image_t *img =
      (qps_image_t *)JS_GetOpaque2(ctx, this_val, g_image_class_id);
  if (!img) return JS_EXCEPTION;
  return JS_NewInt32(ctx, qps_image_width(img));
}

static JSValue js_image_set_width(JSContext *ctx, JSValueConst this_val,
                                  JSValueConst val) {
  qps_image_t *img =
      (qps_image_t *)JS_GetOpaque2(ctx, this_val, g_image_class_id);
  if (!img) return JS_EXCEPTION;
  int32_t w = 0;
  if (JS_ToInt32(ctx, &w, val) != 0) return JS_EXCEPTION;
  qps_image_set_width(img, w);
  return JS_UNDEFINED;
}

static JSValue js_image_get_height(JSContext *ctx, JSValueConst this_val) {
  qps_image_t *img =
      (qps_image_t *)JS_GetOpaque2(ctx, this_val, g_image_class_id);
  if (!img) return JS_EXCEPTION;
  return JS_NewInt32(ctx, qps_image_height(img));
}

static JSValue js_image_set_height(JSContext *ctx, JSValueConst this_val,
                                   JSValueConst val) {
  qps_image_t *img =
      (qps_image_t *)JS_GetOpaque2(ctx, this_val, g_image_class_id);
  if (!img) return JS_EXCEPTION;
  int32_t h = 0;
  if (JS_ToInt32(ctx, &h, val) != 0) return JS_EXCEPTION;
  qps_image_set_height(img, h);
  return JS_UNDEFINED;
}

static JSValue js_image_get_natural_width(JSContext *ctx,
                                          JSValueConst this_val) {
  qps_image_t *img =
      (qps_image_t *)JS_GetOpaque2(ctx, this_val, g_image_class_id);
  if (!img) return JS_EXCEPTION;
  return JS_NewInt32(ctx, qps_image_natural_width(img));
}

static JSValue js_image_get_natural_height(JSContext *ctx,
                                           JSValueConst this_val) {
  qps_image_t *img =
      (qps_image_t *)JS_GetOpaque2(ctx, this_val, g_image_class_id);
  if (!img) return JS_EXCEPTION;
  return JS_NewInt32(ctx, qps_image_natural_height(img));
}

static JSValue js_image_get_complete(JSContext *ctx, JSValueConst this_val) {
  qps_image_t *img =
      (qps_image_t *)JS_GetOpaque2(ctx, this_val, g_image_class_id);
  if (!img) return JS_EXCEPTION;
  return JS_NewBool(ctx, qps_image_complete(img));
}

static JSValue js_image_get_cross_origin(JSContext *ctx,
                                         JSValueConst this_val) {
  qps_image_t *img =
      (qps_image_t *)JS_GetOpaque2(ctx, this_val, g_image_class_id);
  if (!img) return JS_EXCEPTION;
  return JS_NewString(ctx, qps_image_cross_origin(img));
}

static JSValue js_image_set_cross_origin(JSContext *ctx, JSValueConst this_val,
                                         JSValueConst val) {
  qps_image_t *img =
      (qps_image_t *)JS_GetOpaque2(ctx, this_val, g_image_class_id);
  if (!img) return JS_EXCEPTION;
  const char *s = JS_ToCString(ctx, val);
  if (!s) return JS_EXCEPTION;
  qps_image_set_cross_origin(img, s);
  JS_FreeCString(ctx, s);
  return JS_UNDEFINED;
}

static JSValue js_image_add_event_listener(JSContext *ctx,
                                           JSValueConst this_val, int argc,
                                           JSValueConst *argv) {
  (void)ctx;
  (void)this_val;
  (void)argc;
  (void)argv;
  return JS_UNDEFINED;
}

static JSValue js_image_load(JSContext *ctx, JSValueConst this_val, int argc,
                             JSValueConst *argv) {
  qps_image_t *img =
      (qps_image_t *)JS_GetOpaque2(ctx, this_val, g_image_class_id);
  if (!img) return JS_EXCEPTION;
  if (argc < 1) return JS_NewBool(ctx, 0);
  const char *path = JS_ToCString(ctx, argv[0]);
  if (!path) return JS_EXCEPTION;
  bool ok = qps_image_load_from_file(img, path);
  JS_FreeCString(ctx, path);
  return JS_NewBool(ctx, ok ? 1 : 0);
}

static const JSCFunctionListEntry kImageProtoFuncs[] = {
    JS_CGETSET_DEF("src", js_image_get_src, js_image_set_src),
    JS_CGETSET_DEF("width", js_image_get_width, js_image_set_width),
    JS_CGETSET_DEF("height", js_image_get_height, js_image_set_height),
    JS_CGETSET_DEF("naturalWidth", js_image_get_natural_width, NULL),
    JS_CGETSET_DEF("naturalHeight", js_image_get_natural_height, NULL),
    JS_CGETSET_DEF("complete", js_image_get_complete, NULL),
    JS_CGETSET_DEF("crossOrigin", js_image_get_cross_origin,
                   js_image_set_cross_origin),
    JS_CFUNC_DEF("addEventListener", 2, js_image_add_event_listener),
    JS_CFUNC_DEF("load", 1, js_image_load),
};

JSValue qps_register_image_class(JSContext *ctx) {
  if (g_image_class_id == 0) {
    JS_NewClassID(&g_image_class_id);
  }
  JSRuntime *rt = JS_GetRuntime(ctx);
  if (!JS_IsRegisteredClass(rt, g_image_class_id)) {
    JSClassDef def = {0};
    def.class_name = "Image";
    def.finalizer = image_finalizer;
    JS_NewClass(rt, g_image_class_id, &def);
  }
  JSValue proto = JS_GetClassProto(ctx, g_image_class_id);
  if (!JS_IsObject(proto)) {
    JS_FreeValue(ctx, proto);
    proto = JS_NewObject(ctx);
    JS_SetPropertyFunctionList(
        ctx, proto, kImageProtoFuncs,
        (int)(sizeof(kImageProtoFuncs) / sizeof(kImageProtoFuncs[0])));
    JS_SetClassProto(ctx, g_image_class_id, JS_DupValue(ctx, proto));
  }
  JSValue ctor =
      JS_NewCFunction2(ctx, js_image_ctor, "Image", 2, JS_CFUNC_constructor, 0);
  JS_SetConstructor(ctx, ctor, proto);
  JS_FreeValue(ctx, proto);
  return ctor;
}

/* --- Context2D JS class --- */

static void context2d_finalizer(JSRuntime *rt, JSValue val) {
  (void)rt;
  qps_context_t *c2d =
      (qps_context_t *)JS_GetOpaque(val, g_context2d_class_id);
  if (c2d != NULL) {
    qps_context_destroy(c2d);
  }
}

static JSValue js_c2d_ctor(JSContext *ctx, JSValueConst new_target, int argc,
                           JSValueConst *argv) {
  if (argc != 1) {
    return JS_ThrowTypeError(ctx,
                             "CanvasRenderingContext2D requires 1 argument");
  }
  qps_canvas_t *canvas = qps_js_get_canvas(ctx, argv[0]);
  if (canvas == NULL) {
    return JS_ThrowTypeError(ctx, "Expected HTMLCanvasElement");
  }
  JSValue proto = JS_GetPropertyStr(ctx, new_target, "prototype");
  if (JS_IsException(proto)) return JS_EXCEPTION;
  JSValue obj = JS_NewObjectProtoClass(ctx, proto, g_context2d_class_id);
  JS_FreeValue(ctx, proto);
  if (JS_IsException(obj)) return JS_EXCEPTION;

  qps_context_t *c2d = qps_context_create(canvas);
  if (c2d == NULL) {
    JS_FreeValue(ctx, obj);
    return JS_ThrowOutOfMemory(ctx);
  }
  JS_SetOpaque(obj, c2d);
  return obj;
}

#define GET_C2D()                                                              \
  qps_context_t *c2d =                                                         \
      (qps_context_t *)JS_GetOpaque2(ctx, this_val, g_context2d_class_id);     \
  if (!c2d) return JS_EXCEPTION

static JSValue js_c2d_get_fill_style(JSContext *ctx, JSValueConst this_val) {
  GET_C2D();
  qps_style_t style;
  qps_context_get_fill_style(c2d, &style);
  JSValue ret = style_to_js_value(ctx, &style);
  qps_style_destroy(&style);
  return ret;
}

static JSValue js_c2d_set_fill_style(JSContext *ctx, JSValueConst this_val,
                                     JSValueConst val) {
  GET_C2D();
  if (JS_IsString(val)) {
    const char *s = JS_ToCString(ctx, val);
    if (s != NULL) {
      qps_color_t color;
      if (qps_color_try_parse_cstr(s, &color)) {
        qps_context_set_fill_color(c2d, color);
      }
      JS_FreeCString(ctx, s);
    }
  } else if (JS_IsObject(val)) {
    ensure_style_class(ctx);
    qps_style_t *style = (qps_style_t *)JS_GetOpaque(val, g_style_class_id);
    if (style != NULL) {
      qps_context_set_fill_style(c2d, style);
    }
  }
  return JS_UNDEFINED;
}

static JSValue js_c2d_get_stroke_style(JSContext *ctx, JSValueConst this_val) {
  GET_C2D();
  qps_style_t style;
  qps_context_get_stroke_style(c2d, &style);
  JSValue ret = style_to_js_value(ctx, &style);
  qps_style_destroy(&style);
  return ret;
}

static JSValue js_c2d_set_stroke_style(JSContext *ctx, JSValueConst this_val,
                                       JSValueConst val) {
  GET_C2D();
  if (JS_IsString(val)) {
    const char *s = JS_ToCString(ctx, val);
    if (s != NULL) {
      qps_color_t color;
      if (qps_color_try_parse_cstr(s, &color)) {
        qps_context_set_stroke_color(c2d, color);
      }
      JS_FreeCString(ctx, s);
    }
  } else if (JS_IsObject(val)) {
    ensure_style_class(ctx);
    qps_style_t *style = (qps_style_t *)JS_GetOpaque(val, g_style_class_id);
    if (style != NULL) {
      qps_context_set_stroke_style(c2d, style);
    }
  }
  return JS_UNDEFINED;
}

static JSValue js_c2d_get_line_width(JSContext *ctx, JSValueConst this_val) {
  GET_C2D();
  return JS_NewFloat64(ctx, qps_context_get_line_width(c2d));
}

static JSValue js_c2d_set_line_width(JSContext *ctx, JSValueConst this_val,
                                     JSValueConst val) {
  GET_C2D();
  double v = 0.0;
  if (JS_ToFloat64(ctx, &v, val) != 0) return JS_EXCEPTION;
  qps_context_set_line_width(c2d, v);
  return JS_UNDEFINED;
}

static JSValue js_c2d_get_line_cap(JSContext *ctx, JSValueConst this_val) {
  GET_C2D();
  return JS_NewString(ctx, qps_context_get_line_cap(c2d));
}

static JSValue js_c2d_set_line_cap(JSContext *ctx, JSValueConst this_val,
                                   JSValueConst val) {
  GET_C2D();
  if (JS_IsString(val)) {
    const char *s = JS_ToCString(ctx, val);
    if (s) {
      qps_context_set_line_cap(c2d, s);
      JS_FreeCString(ctx, s);
    }
  }
  return JS_UNDEFINED;
}

static JSValue js_c2d_get_line_join(JSContext *ctx, JSValueConst this_val) {
  GET_C2D();
  return JS_NewString(ctx, qps_context_get_line_join(c2d));
}

static JSValue js_c2d_set_line_join(JSContext *ctx, JSValueConst this_val,
                                    JSValueConst val) {
  GET_C2D();
  if (JS_IsString(val)) {
    const char *s = JS_ToCString(ctx, val);
    if (s) {
      qps_context_set_line_join(c2d, s);
      JS_FreeCString(ctx, s);
    }
  }
  return JS_UNDEFINED;
}

static JSValue js_c2d_get_miter_limit(JSContext *ctx, JSValueConst this_val) {
  GET_C2D();
  return JS_NewFloat64(ctx, qps_context_get_miter_limit(c2d));
}

static JSValue js_c2d_set_miter_limit(JSContext *ctx, JSValueConst this_val,
                                      JSValueConst val) {
  GET_C2D();
  double v = 0.0;
  if (JS_ToFloat64(ctx, &v, val) != 0) return JS_EXCEPTION;
  qps_context_set_miter_limit(c2d, v);
  return JS_UNDEFINED;
}

static JSValue js_c2d_get_line_dash_offset(JSContext *ctx,
                                           JSValueConst this_val) {
  GET_C2D();
  return JS_NewFloat64(ctx, qps_context_get_line_dash_offset(c2d));
}

static JSValue js_c2d_set_line_dash_offset(JSContext *ctx,
                                           JSValueConst this_val,
                                           JSValueConst val) {
  GET_C2D();
  double v = 0.0;
  if (JS_ToFloat64(ctx, &v, val) != 0) return JS_EXCEPTION;
  qps_context_set_line_dash_offset(c2d, v);
  return JS_UNDEFINED;
}

static JSValue js_c2d_get_global_alpha(JSContext *ctx, JSValueConst this_val) {
  GET_C2D();
  return JS_NewFloat64(ctx, qps_context_get_global_alpha(c2d));
}

static JSValue js_c2d_set_global_alpha(JSContext *ctx, JSValueConst this_val,
                                       JSValueConst val) {
  GET_C2D();
  double v = 0.0;
  if (JS_ToFloat64(ctx, &v, val) != 0) return JS_EXCEPTION;
  qps_context_set_global_alpha(c2d, v);
  return JS_UNDEFINED;
}

static JSValue js_c2d_get_comp_op(JSContext *ctx, JSValueConst this_val) {
  GET_C2D();
  return JS_NewString(ctx, qps_context_get_global_composite_operation(c2d));
}

static JSValue js_c2d_set_comp_op(JSContext *ctx, JSValueConst this_val,
                                  JSValueConst val) {
  GET_C2D();
  if (JS_IsString(val)) {
    const char *s = JS_ToCString(ctx, val);
    if (s) {
      qps_context_set_global_composite_operation(c2d, s);
      JS_FreeCString(ctx, s);
    }
  }
  return JS_UNDEFINED;
}

static JSValue js_c2d_get_font(JSContext *ctx, JSValueConst this_val) {
  GET_C2D();
  return JS_NewString(ctx, qps_context_get_font(c2d));
}

static JSValue js_c2d_set_font(JSContext *ctx, JSValueConst this_val,
                               JSValueConst val) {
  GET_C2D();
  if (JS_IsString(val)) {
    const char *s = JS_ToCString(ctx, val);
    if (s) {
      qps_context_set_font(c2d, s);
      JS_FreeCString(ctx, s);
    }
  }
  return JS_UNDEFINED;
}

static JSValue js_c2d_get_text_align(JSContext *ctx, JSValueConst this_val) {
  GET_C2D();
  return JS_NewString(ctx, qps_context_get_text_align(c2d));
}

static JSValue js_c2d_set_text_align(JSContext *ctx, JSValueConst this_val,
                                     JSValueConst val) {
  GET_C2D();
  if (JS_IsString(val)) {
    const char *s = JS_ToCString(ctx, val);
    if (s) {
      qps_context_set_text_align(c2d, s);
      JS_FreeCString(ctx, s);
    }
  }
  return JS_UNDEFINED;
}

static JSValue js_c2d_get_text_baseline(JSContext *ctx, JSValueConst this_val) {
  GET_C2D();
  return JS_NewString(ctx, qps_context_get_text_baseline(c2d));
}

static JSValue js_c2d_set_text_baseline(JSContext *ctx, JSValueConst this_val,
                                        JSValueConst val) {
  GET_C2D();
  if (JS_IsString(val)) {
    const char *s = JS_ToCString(ctx, val);
    if (s) {
      qps_context_set_text_baseline(c2d, s);
      JS_FreeCString(ctx, s);
    }
  }
  return JS_UNDEFINED;
}

static JSValue js_c2d_get_direction(JSContext *ctx, JSValueConst this_val) {
  GET_C2D();
  return JS_NewString(ctx, qps_context_get_direction(c2d));
}

static JSValue js_c2d_set_direction(JSContext *ctx, JSValueConst this_val,
                                    JSValueConst val) {
  GET_C2D();
  if (JS_IsString(val)) {
    const char *s = JS_ToCString(ctx, val);
    if (s) {
      qps_context_set_direction(c2d, s);
      JS_FreeCString(ctx, s);
    }
  }
  return JS_UNDEFINED;
}

static JSValue js_c2d_get_letter_spacing(JSContext *ctx,
                                         JSValueConst this_val) {
  GET_C2D();
  return JS_NewString(ctx, qps_context_get_letter_spacing(c2d));
}

static JSValue js_c2d_set_letter_spacing(JSContext *ctx, JSValueConst this_val,
                                         JSValueConst val) {
  GET_C2D();
  if (JS_IsString(val)) {
    const char *s = JS_ToCString(ctx, val);
    if (s) {
      qps_context_set_letter_spacing(c2d, s);
      JS_FreeCString(ctx, s);
    }
  }
  return JS_UNDEFINED;
}

static JSValue js_c2d_get_img_smooth(JSContext *ctx, JSValueConst this_val) {
  GET_C2D();
  return JS_NewBool(ctx, qps_context_get_image_smoothing_enabled(c2d) ? 1 : 0);
}

static JSValue js_c2d_set_img_smooth(JSContext *ctx, JSValueConst this_val,
                                     JSValueConst val) {
  GET_C2D();
  int b = JS_ToBool(ctx, val);
  if (b < 0) return JS_EXCEPTION;
  qps_context_set_image_smoothing_enabled(c2d, b != 0);
  return JS_UNDEFINED;
}

static JSValue js_c2d_get_img_smooth_q(JSContext *ctx, JSValueConst this_val) {
  (void)this_val;
  return JS_NewString(ctx, "low");
}

static JSValue js_c2d_set_img_smooth_q(JSContext *ctx, JSValueConst this_val,
                                       JSValueConst val) {
  (void)ctx;
  (void)this_val;
  (void)val;
  return JS_UNDEFINED;
}

/* --- Context2D methods --- */

static JSValue js_c2d_save(JSContext *ctx, JSValueConst this_val, int argc,
                           JSValueConst *argv) {
  (void)argv;
  GET_C2D();
  if (argc != 0) return JS_ThrowTypeError(ctx, "save takes 0 arguments");
  if (!qps_context_save(c2d)) {
    return JS_ThrowRangeError(ctx, "Canvas save stack depth exceeded");
  }
  return JS_UNDEFINED;
}

static JSValue js_c2d_restore(JSContext *ctx, JSValueConst this_val, int argc,
                              JSValueConst *argv) {
  (void)argv;
  GET_C2D();
  if (argc != 0) return JS_ThrowTypeError(ctx, "restore takes 0 arguments");
  qps_context_restore(c2d);
  return JS_UNDEFINED;
}

static JSValue js_c2d_scale(JSContext *ctx, JSValueConst this_val, int argc,
                            JSValueConst *argv) {
  GET_C2D();
  if (argc != 2) return JS_ThrowTypeError(ctx, "scale requires 2 arguments");
  double x, y;
  if (JS_ToFloat64(ctx, &x, argv[0]) != 0 ||
      JS_ToFloat64(ctx, &y, argv[1]) != 0) {
    return JS_EXCEPTION;
  }
  qps_context_scale(c2d, x, y);
  return JS_UNDEFINED;
}

static JSValue js_c2d_rotate(JSContext *ctx, JSValueConst this_val, int argc,
                             JSValueConst *argv) {
  GET_C2D();
  if (argc != 1) return JS_ThrowTypeError(ctx, "rotate requires 1 argument");
  double angle;
  if (JS_ToFloat64(ctx, &angle, argv[0]) != 0) return JS_EXCEPTION;
  qps_context_rotate(c2d, angle);
  return JS_UNDEFINED;
}

static JSValue js_c2d_translate(JSContext *ctx, JSValueConst this_val, int argc,
                                JSValueConst *argv) {
  GET_C2D();
  if (argc != 2)
    return JS_ThrowTypeError(ctx, "translate requires 2 arguments");
  double x, y;
  if (JS_ToFloat64(ctx, &x, argv[0]) != 0 ||
      JS_ToFloat64(ctx, &y, argv[1]) != 0) {
    return JS_EXCEPTION;
  }
  qps_context_translate(c2d, x, y);
  return JS_UNDEFINED;
}

static JSValue js_c2d_transform(JSContext *ctx, JSValueConst this_val, int argc,
                                JSValueConst *argv) {
  GET_C2D();
  if (argc != 6)
    return JS_ThrowTypeError(ctx, "transform requires 6 arguments");
  double v[6];
  for (int i = 0; i < 6; i++) {
    if (JS_ToFloat64(ctx, &v[i], argv[i]) != 0) return JS_EXCEPTION;
  }
  qps_context_transform(c2d, v[0], v[1], v[2], v[3], v[4], v[5]);
  return JS_UNDEFINED;
}

static JSValue js_c2d_set_transform(JSContext *ctx, JSValueConst this_val,
                                    int argc, JSValueConst *argv) {
  GET_C2D();
  if (argc != 6)
    return JS_ThrowTypeError(ctx, "setTransform requires 6 arguments");
  double v[6];
  for (int i = 0; i < 6; i++) {
    if (JS_ToFloat64(ctx, &v[i], argv[i]) != 0) return JS_EXCEPTION;
  }
  qps_context_set_transform(c2d, v[0], v[1], v[2], v[3], v[4], v[5]);
  return JS_UNDEFINED;
}

static JSValue js_c2d_create_linear_grad(JSContext *ctx, JSValueConst this_val,
                                         int argc, JSValueConst *argv) {
  GET_C2D();
  if (argc != 4)
    return JS_ThrowTypeError(ctx, "createLinearGradient requires 4 arguments");
  double v[4];
  for (int i = 0; i < 4; i++) {
    if (JS_ToFloat64(ctx, &v[i], argv[i]) != 0) return JS_EXCEPTION;
  }
  qps_style_t style;
  qps_context_create_linear_gradient(c2d, v[0], v[1], v[2], v[3], &style);
  JSValue obj = create_style_js_object(ctx, &style);
  qps_style_destroy(&style);
  return obj;
}

static JSValue js_c2d_create_radial_grad(JSContext *ctx, JSValueConst this_val,
                                         int argc, JSValueConst *argv) {
  GET_C2D();
  if (argc != 6)
    return JS_ThrowTypeError(ctx, "createRadialGradient requires 6 arguments");
  double v[6];
  for (int i = 0; i < 6; i++) {
    if (JS_ToFloat64(ctx, &v[i], argv[i]) != 0) return JS_EXCEPTION;
  }
  qps_style_t style;
  qps_context_create_radial_gradient(c2d, v[0], v[1], v[2], v[3], v[4], v[5],
                                     &style);
  JSValue obj = create_style_js_object(ctx, &style);
  qps_style_destroy(&style);
  return obj;
}

static JSValue js_c2d_create_pattern(JSContext *ctx, JSValueConst this_val,
                                     int argc, JSValueConst *argv) {
  GET_C2D();
  if (argc < 1 || argc > 2)
    return JS_ThrowTypeError(ctx, "createPattern requires 1 or 2 arguments");
  qps_canvas_t *img = qps_js_get_canvas(ctx, argv[0]);
  if (img == NULL) {
    return JS_ThrowTypeError(ctx, "createPattern expects a Canvas");
  }
  const char *rep = "repeat";
  const char *rep_cstr = NULL;
  if (argc >= 2 && !JS_IsUndefined(argv[1]) && !JS_IsNull(argv[1])) {
    rep_cstr = JS_ToCString(ctx, argv[1]);
    if (!rep_cstr) return JS_EXCEPTION;
    if (rep_cstr[0] != '\0') {
      rep = rep_cstr;
    }
  }
  qps_style_t style;
  qps_context_create_pattern(c2d, img, rep, &style);
  if (rep_cstr) JS_FreeCString(ctx, rep_cstr);
  JSValue obj = create_style_js_object(ctx, &style);
  qps_style_destroy(&style);
  return obj;
}

static JSValue js_c2d_clear_rect(JSContext *ctx, JSValueConst this_val,
                                 int argc, JSValueConst *argv) {
  GET_C2D();
  if (argc != 4)
    return JS_ThrowTypeError(ctx, "clearRect requires 4 arguments");
  double v[4];
  for (int i = 0; i < 4; i++) {
    if (JS_ToFloat64(ctx, &v[i], argv[i]) != 0) return JS_EXCEPTION;
  }
  qps_context_clear_rect(c2d, v[0], v[1], v[2], v[3]);
  return JS_UNDEFINED;
}

static JSValue js_c2d_fill_rect(JSContext *ctx, JSValueConst this_val, int argc,
                                JSValueConst *argv) {
  GET_C2D();
  if (argc != 4) return JS_ThrowTypeError(ctx, "fillRect requires 4 arguments");
  double v[4];
  for (int i = 0; i < 4; i++) {
    if (JS_ToFloat64(ctx, &v[i], argv[i]) != 0) return JS_EXCEPTION;
  }
  qps_context_fill_rect(c2d, v[0], v[1], v[2], v[3]);
  return JS_UNDEFINED;
}

static JSValue js_c2d_stroke_rect(JSContext *ctx, JSValueConst this_val,
                                  int argc, JSValueConst *argv) {
  GET_C2D();
  if (argc != 4)
    return JS_ThrowTypeError(ctx, "strokeRect requires 4 arguments");
  double v[4];
  for (int i = 0; i < 4; i++) {
    if (JS_ToFloat64(ctx, &v[i], argv[i]) != 0) return JS_EXCEPTION;
  }
  qps_context_stroke_rect(c2d, v[0], v[1], v[2], v[3]);
  return JS_UNDEFINED;
}

static JSValue js_c2d_begin_path(JSContext *ctx, JSValueConst this_val,
                                 int argc, JSValueConst *argv) {
  (void)argv;
  GET_C2D();
  if (argc != 0) return JS_ThrowTypeError(ctx, "beginPath takes 0 arguments");
  qps_context_begin_path(c2d);
  return JS_UNDEFINED;
}

static JSValue js_c2d_close_path(JSContext *ctx, JSValueConst this_val,
                                 int argc, JSValueConst *argv) {
  (void)argv;
  GET_C2D();
  if (argc != 0) return JS_ThrowTypeError(ctx, "closePath takes 0 arguments");
  qps_context_close_path(c2d);
  return JS_UNDEFINED;
}

static JSValue js_c2d_move_to(JSContext *ctx, JSValueConst this_val, int argc,
                              JSValueConst *argv) {
  GET_C2D();
  if (argc != 2) return JS_ThrowTypeError(ctx, "moveTo requires 2 arguments");
  double x, y;
  if (JS_ToFloat64(ctx, &x, argv[0]) != 0 ||
      JS_ToFloat64(ctx, &y, argv[1]) != 0) {
    return JS_EXCEPTION;
  }
  qps_context_move_to(c2d, x, y);
  return JS_UNDEFINED;
}

static JSValue js_c2d_line_to(JSContext *ctx, JSValueConst this_val, int argc,
                              JSValueConst *argv) {
  GET_C2D();
  if (argc != 2) return JS_ThrowTypeError(ctx, "lineTo requires 2 arguments");
  double x, y;
  if (JS_ToFloat64(ctx, &x, argv[0]) != 0 ||
      JS_ToFloat64(ctx, &y, argv[1]) != 0) {
    return JS_EXCEPTION;
  }
  qps_context_line_to(c2d, x, y);
  return JS_UNDEFINED;
}

static JSValue js_c2d_quad_to(JSContext *ctx, JSValueConst this_val, int argc,
                              JSValueConst *argv) {
  GET_C2D();
  if (argc != 4)
    return JS_ThrowTypeError(ctx, "quadraticCurveTo requires 4 arguments");
  double v[4];
  for (int i = 0; i < 4; i++) {
    if (JS_ToFloat64(ctx, &v[i], argv[i]) != 0) return JS_EXCEPTION;
  }
  qps_context_quadratic_curve_to(c2d, v[0], v[1], v[2], v[3]);
  return JS_UNDEFINED;
}

static JSValue js_c2d_bezier_to(JSContext *ctx, JSValueConst this_val, int argc,
                                JSValueConst *argv) {
  GET_C2D();
  if (argc != 6)
    return JS_ThrowTypeError(ctx, "bezierCurveTo requires 6 arguments");
  double v[6];
  for (int i = 0; i < 6; i++) {
    if (JS_ToFloat64(ctx, &v[i], argv[i]) != 0) return JS_EXCEPTION;
  }
  qps_context_bezier_curve_to(c2d, v[0], v[1], v[2], v[3], v[4], v[5]);
  return JS_UNDEFINED;
}

static JSValue js_c2d_arc_to(JSContext *ctx, JSValueConst this_val, int argc,
                             JSValueConst *argv) {
  GET_C2D();
  if (argc != 5) return JS_ThrowTypeError(ctx, "arcTo requires 5 arguments");
  double v[5];
  for (int i = 0; i < 5; i++) {
    if (JS_ToFloat64(ctx, &v[i], argv[i]) != 0) return JS_EXCEPTION;
  }
  if (!qps_context_arc_to(c2d, v[0], v[1], v[2], v[3], v[4])) {
    return JS_ThrowRangeError(ctx, "arcTo radius must be non-negative");
  }
  return JS_UNDEFINED;
}

static JSValue js_c2d_rect(JSContext *ctx, JSValueConst this_val, int argc,
                           JSValueConst *argv) {
  GET_C2D();
  if (argc != 4) return JS_ThrowTypeError(ctx, "rect requires 4 arguments");
  double v[4];
  for (int i = 0; i < 4; i++) {
    if (JS_ToFloat64(ctx, &v[i], argv[i]) != 0) return JS_EXCEPTION;
  }
  qps_context_rect(c2d, v[0], v[1], v[2], v[3]);
  return JS_UNDEFINED;
}

static JSValue js_c2d_arc(JSContext *ctx, JSValueConst this_val, int argc,
                          JSValueConst *argv) {
  GET_C2D();
  if (argc < 5 || argc > 6)
    return JS_ThrowTypeError(ctx, "arc requires 5 or 6 arguments");
  double v[5];
  for (int i = 0; i < 5; i++) {
    if (JS_ToFloat64(ctx, &v[i], argv[i]) != 0) return JS_EXCEPTION;
  }
  bool acw = false;
  if (argc == 6) {
    int b = JS_ToBool(ctx, argv[5]);
    if (b < 0) return JS_EXCEPTION;
    acw = (b != 0);
  }
  if (!qps_context_arc(c2d, v[0], v[1], v[2], v[3], v[4], acw)) {
    return JS_ThrowRangeError(ctx, "arc radius must be non-negative");
  }
  return JS_UNDEFINED;
}

static JSValue js_c2d_fill(JSContext *ctx, JSValueConst this_val, int argc,
                           JSValueConst *argv) {
  GET_C2D();
  if (argc > 1) return JS_ThrowTypeError(ctx, "fill takes 0 or 1 arguments");
  if (argc == 1) {
    const char *rule = JS_ToCString(ctx, argv[0]);
    if (!rule) return JS_EXCEPTION;
    qps_context_fill(c2d, rule);
    JS_FreeCString(ctx, rule);
  } else {
    qps_context_fill(c2d, NULL);
  }
  return JS_UNDEFINED;
}

static JSValue js_c2d_stroke(JSContext *ctx, JSValueConst this_val, int argc,
                             JSValueConst *argv) {
  (void)argv;
  GET_C2D();
  if (argc != 0) return JS_ThrowTypeError(ctx, "stroke takes 0 arguments");
  qps_context_stroke(c2d);
  return JS_UNDEFINED;
}

static JSValue js_c2d_clip(JSContext *ctx, JSValueConst this_val, int argc,
                           JSValueConst *argv) {
  GET_C2D();
  if (argc > 1) return JS_ThrowTypeError(ctx, "clip takes 0 or 1 arguments");
  if (argc == 1) {
    const char *rule = JS_ToCString(ctx, argv[0]);
    if (!rule) return JS_EXCEPTION;
    qps_context_clip(c2d, rule);
    JS_FreeCString(ctx, rule);
  } else {
    qps_context_clip(c2d, NULL);
  }
  return JS_UNDEFINED;
}

static JSValue js_c2d_is_point_in_path(JSContext *ctx, JSValueConst this_val,
                                       int argc, JSValueConst *argv) {
  GET_C2D();
  if (argc < 2 || argc > 3)
    return JS_ThrowTypeError(ctx, "isPointInPath requires 2 or 3 arguments");
  double x, y;
  if (JS_ToFloat64(ctx, &x, argv[0]) != 0 ||
      JS_ToFloat64(ctx, &y, argv[1]) != 0) {
    return JS_EXCEPTION;
  }
  bool res;
  if (argc == 3) {
    const char *rule = JS_ToCString(ctx, argv[2]);
    if (!rule) return JS_EXCEPTION;
    res = qps_context_is_point_in_path(c2d, x, y, rule);
    JS_FreeCString(ctx, rule);
  } else {
    res = qps_context_is_point_in_path(c2d, x, y, NULL);
  }
  return JS_NewBool(ctx, res ? 1 : 0);
}

static JSValue js_c2d_fill_text(JSContext *ctx, JSValueConst this_val, int argc,
                                JSValueConst *argv) {
  GET_C2D();
  if (argc < 3 || argc > 4)
    return JS_ThrowTypeError(ctx, "fillText requires 3 or 4 arguments");
  const char *text = JS_ToCString(ctx, argv[0]);
  if (!text) return JS_EXCEPTION;
  double x, y, mw = 0.0;
  bool has_mw = false;
  if (JS_ToFloat64(ctx, &x, argv[1]) != 0 ||
      JS_ToFloat64(ctx, &y, argv[2]) != 0) {
    JS_FreeCString(ctx, text);
    return JS_EXCEPTION;
  }
  if (argc == 4 && !JS_IsUndefined(argv[3])) {
    if (JS_ToFloat64(ctx, &mw, argv[3]) != 0) {
      JS_FreeCString(ctx, text);
      return JS_EXCEPTION;
    }
    has_mw = true;
  }
  qps_context_fill_text(c2d, text, x, y, has_mw, mw);
  JS_FreeCString(ctx, text);
  return JS_UNDEFINED;
}

static JSValue js_c2d_stroke_text(JSContext *ctx, JSValueConst this_val,
                                  int argc, JSValueConst *argv) {
  GET_C2D();
  if (argc < 3 || argc > 4)
    return JS_ThrowTypeError(ctx, "strokeText requires 3 or 4 arguments");
  const char *text = JS_ToCString(ctx, argv[0]);
  if (!text) return JS_EXCEPTION;
  double x, y, mw = 0.0;
  bool has_mw = false;
  if (JS_ToFloat64(ctx, &x, argv[1]) != 0 ||
      JS_ToFloat64(ctx, &y, argv[2]) != 0) {
    JS_FreeCString(ctx, text);
    return JS_EXCEPTION;
  }
  if (argc == 4 && !JS_IsUndefined(argv[3])) {
    if (JS_ToFloat64(ctx, &mw, argv[3]) != 0) {
      JS_FreeCString(ctx, text);
      return JS_EXCEPTION;
    }
    has_mw = true;
  }
  qps_context_stroke_text(c2d, text, x, y, has_mw, mw);
  JS_FreeCString(ctx, text);
  return JS_UNDEFINED;
}

static JSValue js_c2d_measure_text(JSContext *ctx, JSValueConst this_val,
                                   int argc, JSValueConst *argv) {
  GET_C2D();
  if (argc != 1)
    return JS_ThrowTypeError(ctx, "measureText requires 1 argument");
  const char *text = JS_ToCString(ctx, argv[0]);
  if (!text) return JS_EXCEPTION;
  qps_text_metrics_t m = qps_context_measure_text(c2d, text);
  JS_FreeCString(ctx, text);

  JSValue obj = JS_NewObject(ctx);
  JS_SetPropertyStr(ctx, obj, "width", JS_NewFloat64(ctx, m.width));
  JS_SetPropertyStr(ctx, obj, "actualBoundingBoxLeft",
                    JS_NewFloat64(ctx, m.actual_bounding_box_left));
  JS_SetPropertyStr(ctx, obj, "actualBoundingBoxRight",
                    JS_NewFloat64(ctx, m.actual_bounding_box_right));
  JS_SetPropertyStr(ctx, obj, "actualBoundingBoxAscent",
                    JS_NewFloat64(ctx, m.actual_bounding_box_ascent));
  JS_SetPropertyStr(ctx, obj, "actualBoundingBoxDescent",
                    JS_NewFloat64(ctx, m.actual_bounding_box_descent));
  JS_SetPropertyStr(ctx, obj, "fontBoundingBoxAscent",
                    JS_NewFloat64(ctx, m.font_bounding_box_ascent));
  JS_SetPropertyStr(ctx, obj, "fontBoundingBoxDescent",
                    JS_NewFloat64(ctx, m.font_bounding_box_descent));
  JS_SetPropertyStr(ctx, obj, "emHeightAscent",
                    JS_NewFloat64(ctx, m.em_height_ascent));
  JS_SetPropertyStr(ctx, obj, "emHeightDescent",
                    JS_NewFloat64(ctx, m.em_height_descent));
  return obj;
}

static JSValue js_c2d_draw_image(JSContext *ctx, JSValueConst this_val,
                                 int argc, JSValueConst *argv) {
  GET_C2D();
  if (argc < 1) return JS_ThrowTypeError(ctx, "drawImage requires arguments");

  const BLImageCore *src_img = NULL;
  qps_canvas_t *cvs = qps_js_get_canvas(ctx, argv[0]);
  if (cvs != NULL) {
    src_img = qps_canvas_surface_const(cvs);
  } else {
    qps_image_t *img = qps_js_get_image(ctx, argv[0]);
    if (img != NULL) {
      src_img = &img->surface;
    }
  }
  if (src_img == NULL) {
    return JS_ThrowTypeError(ctx, "drawImage expects Canvas or Image");
  }

  if (argc == 3) {
    double dx, dy;
    if (JS_ToFloat64(ctx, &dx, argv[1]) != 0 ||
        JS_ToFloat64(ctx, &dy, argv[2]) != 0) {
      return JS_EXCEPTION;
    }
    qps_context_draw_image_xy(c2d, src_img, dx, dy);
  } else if (argc == 5) {
    double v[4];
    for (int i = 0; i < 4; i++) {
      if (JS_ToFloat64(ctx, &v[i], argv[1 + i]) != 0) return JS_EXCEPTION;
    }
    BLRect dst = {v[0], v[1], v[2], v[3]};
    qps_context_draw_image_rect(c2d, src_img, &dst);
  } else if (argc == 9) {
    double v[8];
    for (int i = 0; i < 8; i++) {
      if (JS_ToFloat64(ctx, &v[i], argv[1 + i]) != 0) return JS_EXCEPTION;
    }
    BLRectI src = {(int)v[0], (int)v[1], (int)v[2], (int)v[3]};
    BLRect dst = {v[4], v[5], v[6], v[7]};
    qps_context_draw_image_sub(c2d, src_img, &dst, &src);
  } else {
    return JS_ThrowTypeError(ctx, "drawImage expects 3, 5, or 9 arguments");
  }
  return JS_UNDEFINED;
}

static JSValue js_c2d_create_image_data(JSContext *ctx, JSValueConst this_val,
                                        int argc, JSValueConst *argv) {
  (void)this_val;
  int32_t w = 0, h = 0;
  if (argc == 1) {
    JSValue wv = JS_GetPropertyStr(ctx, argv[0], "width");
    JSValue hv = JS_GetPropertyStr(ctx, argv[0], "height");
    JS_ToInt32(ctx, &w, wv);
    JS_ToInt32(ctx, &h, hv);
    JS_FreeValue(ctx, wv);
    JS_FreeValue(ctx, hv);
  } else if (argc >= 2) {
    if (JS_ToInt32(ctx, &w, argv[0]) != 0 ||
        JS_ToInt32(ctx, &h, argv[1]) != 0) {
      return JS_EXCEPTION;
    }
    if (w == INT32_MIN || h == INT32_MIN) {
      return JS_ThrowRangeError(ctx, "Invalid ImageData dimensions");
    }
    if (w < 0) w = -w;
    if (h < 0) h = -h;
  } else {
    return JS_ThrowTypeError(ctx, "createImageData requires 1 or 2 arguments");
  }
  if (w <= 0 || h <= 0 ||
      (size_t)w > ((size_t)INT32_MAX / 4u) / (size_t)h) {
    return JS_ThrowRangeError(ctx, "Invalid ImageData dimensions");
  }

  size_t length = (size_t)w * (size_t)h * 4u;
  JSValue len_val = JS_NewInt32(ctx, (int32_t)length);
  JSValue ta = JS_NewTypedArray(ctx, 1, &len_val, JS_TYPED_ARRAY_UINT8C);
  JS_FreeValue(ctx, len_val);
  if (JS_IsException(ta)) return JS_EXCEPTION;

  JSValue img_data = JS_NewObject(ctx);
  JS_SetPropertyStr(ctx, img_data, "width", JS_NewInt32(ctx, w));
  JS_SetPropertyStr(ctx, img_data, "height", JS_NewInt32(ctx, h));
  JS_SetPropertyStr(ctx, img_data, "data", ta);
  return img_data;
}

static JSValue js_c2d_get_image_data(JSContext *ctx, JSValueConst this_val,
                                     int argc, JSValueConst *argv) {
  GET_C2D();
  if (argc < 4)
    return JS_ThrowTypeError(ctx, "getImageData requires 4 arguments");
  double dsx, dsy, dsw, dsh;
  if (JS_ToFloat64(ctx, &dsx, argv[0]) != 0 ||
      JS_ToFloat64(ctx, &dsy, argv[1]) != 0 ||
      JS_ToFloat64(ctx, &dsw, argv[2]) != 0 ||
      JS_ToFloat64(ctx, &dsh, argv[3]) != 0) {
    return JS_EXCEPTION;
  }
  int sx = (int)dsx;
  int sy = (int)dsy;
  int sw = (int)fabs(dsw);
  int sh = (int)fabs(dsh);
  if (sw <= 0 || sh <= 0) {
    return JS_ThrowRangeError(ctx, "Invalid getImageData dimensions");
  }

  qps_image_data_t buf = qps_context_get_image_data(c2d, sx, sy, sw, sh);
  size_t length = (size_t)sw * (size_t)sh * 4u;
  JSValue len_val = JS_NewInt32(ctx, (int32_t)length);
  JSValue ta = JS_NewTypedArray(ctx, 1, &len_val, JS_TYPED_ARRAY_UINT8C);
  JS_FreeValue(ctx, len_val);
  if (JS_IsException(ta)) {
    free(buf.data);
    return JS_EXCEPTION;
  }

  size_t byte_offset = 0, byte_length = 0, bpe = 0;
  JSValue ab = JS_GetTypedArrayBuffer(ctx, ta, &byte_offset, &byte_length, &bpe);
  if (!JS_IsException(ab)) {
    size_t ab_size = 0;
    uint8_t *raw = JS_GetArrayBuffer(ctx, &ab_size, ab);
    if (raw != NULL && buf.data != NULL) {
      size_t copy_len = buf.data_len < byte_length ? buf.data_len : byte_length;
      memcpy(raw + byte_offset, buf.data, copy_len);
    }
    JS_FreeValue(ctx, ab);
  }
  free(buf.data);

  JSValue img_data = JS_NewObject(ctx);
  JS_SetPropertyStr(ctx, img_data, "width", JS_NewInt32(ctx, sw));
  JS_SetPropertyStr(ctx, img_data, "height", JS_NewInt32(ctx, sh));
  JS_SetPropertyStr(ctx, img_data, "data", ta);
  return img_data;
}

static JSValue js_c2d_put_image_data(JSContext *ctx, JSValueConst this_val,
                                     int argc, JSValueConst *argv) {
  GET_C2D();
  if (argc < 3)
    return JS_ThrowTypeError(ctx, "putImageData requires at least 3 arguments");
  double ddx, ddy;
  if (JS_ToFloat64(ctx, &ddx, argv[1]) != 0 ||
      JS_ToFloat64(ctx, &ddy, argv[2]) != 0) {
    return JS_EXCEPTION;
  }
  int dx = (int)ddx;
  int dy = (int)ddy;

  JSValue wv = JS_GetPropertyStr(ctx, argv[0], "width");
  JSValue hv = JS_GetPropertyStr(ctx, argv[0], "height");
  JSValue data_arr = JS_GetPropertyStr(ctx, argv[0], "data");
  int32_t w = 0, h = 0;
  JS_ToInt32(ctx, &w, wv);
  JS_ToInt32(ctx, &h, hv);
  JS_FreeValue(ctx, wv);
  JS_FreeValue(ctx, hv);

  if (w <= 0 || h <= 0) {
    JS_FreeValue(ctx, data_arr);
    return JS_UNDEFINED;
  }

  BLRectI dirty = {0, 0, w, h};
  if (argc >= 7) {
    double v[4];
    for (int i = 0; i < 4; i++) {
      if (JS_ToFloat64(ctx, &v[i], argv[3 + i]) != 0) {
        JS_FreeValue(ctx, data_arr);
        return JS_EXCEPTION;
      }
    }
    dirty.x = (int)v[0];
    dirty.y = (int)v[1];
    dirty.w = (int)v[2];
    dirty.h = (int)v[3];
  }

  size_t byte_offset = 0, byte_length = 0, bpe = 0;
  JSValue ab =
      JS_GetTypedArrayBuffer(ctx, data_arr, &byte_offset, &byte_length, &bpe);
  if (!JS_IsException(ab)) {
    size_t ab_size = 0;
    uint8_t *raw = JS_GetArrayBuffer(ctx, &ab_size, ab);
    if (raw != NULL) {
      qps_image_data_t buf;
      buf.width = w;
      buf.height = h;
      buf.data = raw + byte_offset;
      buf.data_len = byte_length;
      qps_context_put_image_data(c2d, &buf, dx, dy, &dirty);
    }
    JS_FreeValue(ctx, ab);
  }
  JS_FreeValue(ctx, data_arr);
  return JS_UNDEFINED;
}

static JSValue js_c2d_set_line_dash(JSContext *ctx, JSValueConst this_val,
                                    int argc, JSValueConst *argv) {
  GET_C2D();
  if (argc != 1 || !JS_IsArray(ctx, argv[0])) {
    return JS_ThrowTypeError(ctx, "setLineDash requires an array");
  }
  JSValue len_val = JS_GetPropertyStr(ctx, argv[0], "length");
  uint32_t len = 0;
  JS_ToUint32(ctx, &len, len_val);
  JS_FreeValue(ctx, len_val);

  double *segs = NULL;
  if (len > 0) {
    segs = (double *)malloc(len * sizeof(double));
    if (!segs) return JS_ThrowOutOfMemory(ctx);
    for (uint32_t i = 0; i < len; i++) {
      JSValue elem = JS_GetPropertyUint32(ctx, argv[0], i);
      int err = JS_ToFloat64(ctx, &segs[i], elem);
      JS_FreeValue(ctx, elem);
      if (err != 0) {
        free(segs);
        return JS_EXCEPTION;
      }
    }
  }
  qps_context_set_line_dash(c2d, segs, len);
  free(segs);
  return JS_UNDEFINED;
}

static JSValue js_c2d_get_line_dash(JSContext *ctx, JSValueConst this_val,
                                    int argc, JSValueConst *argv) {
  (void)argv;
  GET_C2D();
  if (argc != 0) return JS_ThrowTypeError(ctx, "getLineDash takes 0 arguments");
  size_t count = 0;
  double *segs = qps_context_get_line_dash(c2d, &count);
  JSValue arr = JS_NewArray(ctx);
  for (size_t i = 0; i < count; i++) {
    JS_SetPropertyUint32(ctx, arr, (uint32_t)i, JS_NewFloat64(ctx, segs[i]));
  }
  free(segs);
  return arr;
}

static const JSCFunctionListEntry kContext2dProtoFuncs[] = {
    JS_CGETSET_DEF("fillStyle", js_c2d_get_fill_style, js_c2d_set_fill_style),
    JS_CGETSET_DEF("strokeStyle", js_c2d_get_stroke_style,
                   js_c2d_set_stroke_style),
    JS_CGETSET_DEF("lineWidth", js_c2d_get_line_width, js_c2d_set_line_width),
    JS_CGETSET_DEF("lineCap", js_c2d_get_line_cap, js_c2d_set_line_cap),
    JS_CGETSET_DEF("lineJoin", js_c2d_get_line_join, js_c2d_set_line_join),
    JS_CGETSET_DEF("miterLimit", js_c2d_get_miter_limit,
                   js_c2d_set_miter_limit),
    JS_CGETSET_DEF("lineDashOffset", js_c2d_get_line_dash_offset,
                   js_c2d_set_line_dash_offset),
    JS_CGETSET_DEF("globalAlpha", js_c2d_get_global_alpha,
                   js_c2d_set_global_alpha),
    JS_CGETSET_DEF("globalCompositeOperation", js_c2d_get_comp_op,
                   js_c2d_set_comp_op),
    JS_CGETSET_DEF("font", js_c2d_get_font, js_c2d_set_font),
    JS_CGETSET_DEF("textAlign", js_c2d_get_text_align, js_c2d_set_text_align),
    JS_CGETSET_DEF("textBaseline", js_c2d_get_text_baseline,
                   js_c2d_set_text_baseline),
    JS_CGETSET_DEF("direction", js_c2d_get_direction, js_c2d_set_direction),
    JS_CGETSET_DEF("letterSpacing", js_c2d_get_letter_spacing,
                   js_c2d_set_letter_spacing),
    JS_CGETSET_DEF("imageSmoothingEnabled", js_c2d_get_img_smooth,
                   js_c2d_set_img_smooth),
    JS_CGETSET_DEF("imageSmoothingQuality", js_c2d_get_img_smooth_q,
                   js_c2d_set_img_smooth_q),
    JS_CFUNC_DEF("setLineDash", 1, js_c2d_set_line_dash),
    JS_CFUNC_DEF("getLineDash", 0, js_c2d_get_line_dash),
    JS_CFUNC_DEF("save", 0, js_c2d_save),
    JS_CFUNC_DEF("restore", 0, js_c2d_restore),
    JS_CFUNC_DEF("scale", 2, js_c2d_scale),
    JS_CFUNC_DEF("rotate", 1, js_c2d_rotate),
    JS_CFUNC_DEF("translate", 2, js_c2d_translate),
    JS_CFUNC_DEF("transform", 6, js_c2d_transform),
    JS_CFUNC_DEF("setTransform", 6, js_c2d_set_transform),
    JS_CFUNC_DEF("createLinearGradient", 4, js_c2d_create_linear_grad),
    JS_CFUNC_DEF("createRadialGradient", 6, js_c2d_create_radial_grad),
    JS_CFUNC_DEF("createPattern", 2, js_c2d_create_pattern),
    JS_CFUNC_DEF("clearRect", 4, js_c2d_clear_rect),
    JS_CFUNC_DEF("fillRect", 4, js_c2d_fill_rect),
    JS_CFUNC_DEF("strokeRect", 4, js_c2d_stroke_rect),
    JS_CFUNC_DEF("beginPath", 0, js_c2d_begin_path),
    JS_CFUNC_DEF("closePath", 0, js_c2d_close_path),
    JS_CFUNC_DEF("moveTo", 2, js_c2d_move_to),
    JS_CFUNC_DEF("lineTo", 2, js_c2d_line_to),
    JS_CFUNC_DEF("quadraticCurveTo", 4, js_c2d_quad_to),
    JS_CFUNC_DEF("bezierCurveTo", 6, js_c2d_bezier_to),
    JS_CFUNC_DEF("arcTo", 5, js_c2d_arc_to),
    JS_CFUNC_DEF("rect", 4, js_c2d_rect),
    JS_CFUNC_DEF("arc", 6, js_c2d_arc),
    JS_CFUNC_DEF("fill", 0, js_c2d_fill),
    JS_CFUNC_DEF("stroke", 0, js_c2d_stroke),
    JS_CFUNC_DEF("clip", 1, js_c2d_clip),
    JS_CFUNC_DEF("isPointInPath", 3, js_c2d_is_point_in_path),
    JS_CFUNC_DEF("fillText", 4, js_c2d_fill_text),
    JS_CFUNC_DEF("strokeText", 4, js_c2d_stroke_text),
    JS_CFUNC_DEF("measureText", 1, js_c2d_measure_text),
    JS_CFUNC_DEF("drawImage", 9, js_c2d_draw_image),
    JS_CFUNC_DEF("createImageData", 2, js_c2d_create_image_data),
    JS_CFUNC_DEF("getImageData", 4, js_c2d_get_image_data),
    JS_CFUNC_DEF("putImageData", 7, js_c2d_put_image_data),
};

JSValue qps_register_context2d_class(JSContext *ctx) {
  if (g_context2d_class_id == 0) {
    JS_NewClassID(&g_context2d_class_id);
  }
  JSRuntime *rt = JS_GetRuntime(ctx);
  if (!JS_IsRegisteredClass(rt, g_context2d_class_id)) {
    JSClassDef def = {0};
    def.class_name = "CanvasRenderingContext2D";
    def.finalizer = context2d_finalizer;
    JS_NewClass(rt, g_context2d_class_id, &def);
  }
  JSValue proto = JS_GetClassProto(ctx, g_context2d_class_id);
  if (!JS_IsObject(proto)) {
    JS_FreeValue(ctx, proto);
    proto = JS_NewObject(ctx);
    JS_SetPropertyFunctionList(
        ctx, proto, kContext2dProtoFuncs,
        (int)(sizeof(kContext2dProtoFuncs) / sizeof(kContext2dProtoFuncs[0])));
    JS_SetClassProto(ctx, g_context2d_class_id, JS_DupValue(ctx, proto));
  }
  JSValue ctor = JS_NewCFunction2(ctx, js_c2d_ctor, "CanvasRenderingContext2D",
                                  1, JS_CFUNC_constructor, 0);
  JS_SetConstructor(ctx, ctor, proto);
  JS_FreeValue(ctx, proto);
  return ctor;
}

/* --- Canvas JS class --- */

static void canvas_finalizer(JSRuntime *rt, JSValue val) {
  (void)rt;
  qps_canvas_t *cvs = (qps_canvas_t *)JS_GetOpaque(val, g_canvas_class_id);
  if (cvs != NULL) {
    qps_canvas_destroy(cvs);
  }
}

static JSValue js_canvas_ctor(JSContext *ctx, JSValueConst new_target, int argc,
                              JSValueConst *argv) {
  int32_t width = 0, height = 0;
  if (argc >= 1 && JS_ToInt32(ctx, &width, argv[0]) != 0) return JS_EXCEPTION;
  if (argc >= 2 && JS_ToInt32(ctx, &height, argv[1]) != 0) return JS_EXCEPTION;

  qps_canvas_t *cvs = qps_canvas_create(width, height);
  if (cvs == NULL) {
    return JS_ThrowRangeError(ctx, "Invalid canvas dimensions");
  }

  JSValue proto = JS_GetPropertyStr(ctx, new_target, "prototype");
  if (JS_IsException(proto)) {
    qps_canvas_destroy(cvs);
    return JS_EXCEPTION;
  }
  JSValue obj = JS_NewObjectProtoClass(ctx, proto, g_canvas_class_id);
  JS_FreeValue(ctx, proto);
  if (JS_IsException(obj)) {
    qps_canvas_destroy(cvs);
    return JS_EXCEPTION;
  }
  JS_SetOpaque(obj, cvs);
  return obj;
}

static JSValue js_create_canvas(JSContext *ctx, JSValueConst this_val, int argc,
                                JSValueConst *argv) {
  (void)this_val;
  qps_log_debug("createCanvas");
  int32_t width = 300, height = 150;
  if (argc >= 1 && !JS_IsUndefined(argv[0])) {
    if (JS_ToInt32(ctx, &width, argv[0]) != 0) return JS_EXCEPTION;
  }
  if (argc >= 2 && !JS_IsUndefined(argv[1])) {
    if (JS_ToInt32(ctx, &height, argv[1]) != 0) return JS_EXCEPTION;
  }
  qps_canvas_t *cvs = qps_canvas_create(width, height);
  if (cvs == NULL) {
    return JS_ThrowRangeError(ctx, "Invalid canvas dimensions");
  }
  JSValue obj = JS_NewObjectClass(ctx, g_canvas_class_id);
  if (JS_IsException(obj)) {
    qps_canvas_destroy(cvs);
    return JS_EXCEPTION;
  }
  JS_SetOpaque(obj, cvs);
  return obj;
}

#define GET_CVS()                                                              \
  qps_canvas_t *cvs =                                                          \
      (qps_canvas_t *)JS_GetOpaque2(ctx, this_val, g_canvas_class_id);         \
  if (!cvs) return JS_EXCEPTION

static JSValue js_canvas_get_context(JSContext *ctx, JSValueConst this_val,
                                     int argc, JSValueConst *argv) {
  GET_CVS();
  qps_log_debug("getContext");
  if (argc < 1) return JS_NULL;
  const char *kind = JS_ToCString(ctx, argv[0]);
  if (!kind) return JS_EXCEPTION;
  bool is_2d = (strcmp(kind, "2d") == 0);
  JS_FreeCString(ctx, kind);
  if (!is_2d) return JS_NULL;

  JSValue cached = JS_GetPropertyStr(ctx, this_val, "_context2d");
  if (!JS_IsUndefined(cached) && !JS_IsNull(cached)) {
    return cached;
  }
  JS_FreeValue(ctx, cached);

  qps_context_t *c2d = qps_context_create(cvs);
  if (c2d == NULL) return JS_ThrowOutOfMemory(ctx);
  JSValue obj = JS_NewObjectClass(ctx, g_context2d_class_id);
  if (JS_IsException(obj)) {
    qps_context_destroy(c2d);
    return JS_EXCEPTION;
  }
  JS_SetOpaque(obj, c2d);

  JS_DefinePropertyValueStr(ctx, obj, "canvas", JS_DupValue(ctx, this_val),
                            JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
  JS_SetPropertyStr(ctx, this_val, "_context2d", JS_DupValue(ctx, obj));
  return obj;
}

static JSValue js_canvas_get_width(JSContext *ctx, JSValueConst this_val) {
  GET_CVS();
  return JS_NewInt32(ctx, qps_canvas_width(cvs));
}

static JSValue js_canvas_set_width(JSContext *ctx, JSValueConst this_val,
                                   JSValueConst val) {
  GET_CVS();
  int32_t w = 0;
  if (JS_ToInt32(ctx, &w, val) != 0) return JS_EXCEPTION;
  qps_canvas_set_width(cvs, w);
  return JS_UNDEFINED;
}

static JSValue js_canvas_get_height(JSContext *ctx, JSValueConst this_val) {
  GET_CVS();
  return JS_NewInt32(ctx, qps_canvas_height(cvs));
}

static JSValue js_canvas_set_height(JSContext *ctx, JSValueConst this_val,
                                    JSValueConst val) {
  GET_CVS();
  int32_t h = 0;
  if (JS_ToInt32(ctx, &h, val) != 0) return JS_EXCEPTION;
  qps_canvas_set_height(cvs, h);
  return JS_UNDEFINED;
}

static JSValue js_canvas_get_type(JSContext *ctx, JSValueConst this_val) {
  (void)this_val;
  return JS_NewString(ctx, "image");
}

static JSValue js_canvas_set_type(JSContext *ctx, JSValueConst this_val,
                                  JSValueConst val) {
  (void)ctx;
  (void)this_val;
  (void)val;
  return JS_UNDEFINED;
}

static JSValue js_canvas_to_data_url(JSContext *ctx, JSValueConst this_val,
                                     int argc, JSValueConst *argv) {
  GET_CVS();
  const char *type = "image/png";
  const char *type_cstr = NULL;
  if (argc >= 1 && JS_IsString(argv[0])) {
    type_cstr = JS_ToCString(ctx, argv[0]);
    if (type_cstr) type = type_cstr;
  }
  char *url = qps_canvas_to_data_url(cvs, type);
  if (type_cstr) JS_FreeCString(ctx, type_cstr);
  if (!url) return JS_ThrowOutOfMemory(ctx);
  JSValue ret = JS_NewString(ctx, url);
  free(url);
  return ret;
}

static JSValue js_canvas_write(JSContext *ctx, JSValueConst this_val, int argc,
                               JSValueConst *argv) {
  GET_CVS();
  if (argc < 1) return JS_NULL;
  const char *path = JS_ToCString(ctx, argv[0]);
  if (!path) return JS_EXCEPTION;
  bool ok = qps_canvas_write(cvs, path);
  if (!ok) {
    JSValue err =
        JS_ThrowInternalError(ctx, "Failed to write image file: %s", path);
    JS_FreeCString(ctx, path);
    return err;
  }
  JS_FreeCString(ctx, path);
  return JS_NULL;
}

static JSValue js_canvas_get_attr(JSContext *ctx, JSValueConst this_val,
                                  int argc, JSValueConst *argv) {
  GET_CVS();
  if (argc != 1)
    return JS_ThrowTypeError(ctx, "getAttribute requires 1 argument");
  const char *attr = JS_ToCString(ctx, argv[0]);
  if (!attr) return JS_EXCEPTION;
  const char *v = qps_canvas_get_attribute(cvs, attr);
  JS_FreeCString(ctx, attr);
  return JS_NewString(ctx, v);
}

static JSValue js_canvas_has_attr(JSContext *ctx, JSValueConst this_val,
                                  int argc, JSValueConst *argv) {
  GET_CVS();
  if (argc != 1)
    return JS_ThrowTypeError(ctx, "hasAttribute requires 1 argument");
  const char *attr = JS_ToCString(ctx, argv[0]);
  if (!attr) return JS_EXCEPTION;
  bool v = qps_canvas_has_attribute(cvs, attr);
  JS_FreeCString(ctx, attr);
  return JS_NewBool(ctx, v ? 1 : 0);
}

static JSValue js_canvas_add_event_listener(JSContext *ctx,
                                            JSValueConst this_val, int argc,
                                            JSValueConst *argv) {
  (void)ctx;
  (void)this_val;
  (void)argc;
  (void)argv;
  return JS_UNDEFINED;
}

static JSValue js_canvas_get_style(JSContext *ctx, JSValueConst this_val) {
  (void)this_val;
  return JS_NewObject(ctx);
}

static JSValue js_canvas_set_style(JSContext *ctx, JSValueConst this_val,
                                   JSValueConst val) {
  (void)this_val;
  (void)val;
  return JS_ThrowInternalError(ctx, "Unimplemented");
}

static JSValue js_canvas_get_owner_doc(JSContext *ctx, JSValueConst this_val) {
  (void)this_val;
  JSValue global = JS_GetGlobalObject(ctx);
  JSValue self = JS_GetPropertyStr(ctx, global, "self");
  JSValue doc = JS_GetPropertyStr(ctx, self, "document");
  JS_FreeValue(ctx, self);
  JS_FreeValue(ctx, global);
  return doc;
}

static JSValue js_canvas_set_owner_doc(JSContext *ctx, JSValueConst this_val,
                                       JSValueConst val) {
  (void)this_val;
  (void)val;
  return JS_ThrowInternalError(ctx, "Unimplemented");
}

static const JSCFunctionListEntry kCanvasProtoFuncs[] = {
    JS_CFUNC_DEF("getContext", 1, js_canvas_get_context),
    JS_CGETSET_DEF("width", js_canvas_get_width, js_canvas_set_width),
    JS_CGETSET_DEF("height", js_canvas_get_height, js_canvas_set_height),
    JS_CGETSET_DEF("type", js_canvas_get_type, js_canvas_set_type),
    JS_CFUNC_DEF("toDataURL", 1, js_canvas_to_data_url),
    JS_CFUNC_DEF("write", 1, js_canvas_write),
    JS_CFUNC_DEF("getAttribute", 1, js_canvas_get_attr),
    JS_CFUNC_DEF("hasAttribute", 1, js_canvas_has_attr),
    JS_CFUNC_DEF("addEventListener", 3, js_canvas_add_event_listener),
    JS_CGETSET_DEF("style", js_canvas_get_style, js_canvas_set_style),
    JS_CGETSET_DEF("ownerDocument", js_canvas_get_owner_doc,
                   js_canvas_set_owner_doc),
};

JSValue qps_register_canvas_class(JSContext *ctx) {
  if (g_canvas_class_id == 0) {
    JS_NewClassID(&g_canvas_class_id);
  }
  JSRuntime *rt = JS_GetRuntime(ctx);
  if (!JS_IsRegisteredClass(rt, g_canvas_class_id)) {
    JSClassDef def = {0};
    def.class_name = "HTMLCanvasElement";
    def.finalizer = canvas_finalizer;
    JS_NewClass(rt, g_canvas_class_id, &def);
  }
  JSValue proto = JS_GetClassProto(ctx, g_canvas_class_id);
  if (!JS_IsObject(proto)) {
    JS_FreeValue(ctx, proto);
    proto = JS_NewObject(ctx);
    JS_SetPropertyFunctionList(
        ctx, proto, kCanvasProtoFuncs,
        (int)(sizeof(kCanvasProtoFuncs) / sizeof(kCanvasProtoFuncs[0])));
    JS_SetClassProto(ctx, g_canvas_class_id, JS_DupValue(ctx, proto));
  }
  JSValue ctor = JS_NewCFunction2(ctx, js_canvas_ctor, "HTMLCanvasElement", 3,
                                  JS_CFUNC_constructor, 0);
  JS_SetConstructor(ctx, ctor, proto);
  JS_FreeValue(ctx, proto);
  return ctor;
}

JSValue qps_new_create_canvas_fn(JSContext *ctx) {
  return JS_NewCFunction(ctx, js_create_canvas, "createCanvas", 3);
}

/* --- Native 'canvas' ES module --- */

static int canvas_module_init(JSContext *ctx, JSModuleDef *m) {
  JSValue canvas_ctor = qps_register_canvas_class(ctx);
  JS_SetModuleExport(ctx, m, "Canvas", canvas_ctor);

  JSValue c2d_ctor = qps_register_context2d_class(ctx);
  JS_SetModuleExport(ctx, m, "CanvasRenderingContext2D", c2d_ctor);

  JSValue img_ctor = qps_register_image_class(ctx);
  JS_SetModuleExport(ctx, m, "Image", img_ctor);

  JSValue create_canvas = qps_new_create_canvas_fn(ctx);
  JS_SetModuleExport(ctx, m, "createCanvas", create_canvas);
  return 0;
}

void qps_register_canvas_module(JSContext *ctx) {
  JSModuleDef *m = JS_NewCModule(ctx, "canvas", canvas_module_init);
  if (m != NULL) {
    JS_AddModuleExport(ctx, m, "Canvas");
    JS_AddModuleExport(ctx, m, "CanvasRenderingContext2D");
    JS_AddModuleExport(ctx, m, "Image");
    JS_AddModuleExport(ctx, m, "createCanvas");
  }
}

qps_canvas_t *qps_js_get_canvas(JSContext *ctx, JSValueConst val) {
  (void)ctx;
  if (g_canvas_class_id == 0) return NULL;
  return (qps_canvas_t *)JS_GetOpaque(val, g_canvas_class_id);
}

qps_context_t *qps_js_get_context2d(JSContext *ctx, JSValueConst val) {
  (void)ctx;
  if (g_context2d_class_id == 0) return NULL;
  return (qps_context_t *)JS_GetOpaque(val, g_context2d_class_id);
}

qps_image_t *qps_js_get_image(JSContext *ctx, JSValueConst val) {
  (void)ctx;
  if (g_image_class_id == 0) return NULL;
  return (qps_image_t *)JS_GetOpaque(val, g_image_class_id);
}
