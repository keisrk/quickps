#include "libquickps/canvas/facade.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "libquickps/canvas/facade_ops.h"
#include "libquickps/logger.h"
#include "libquickps/owned.h"
#include "libquickps/qjs.h"

#ifdef __clang__
#pragma clang diagnostic ignored "-Wc99-extensions"
#endif

namespace qps {
JSClassID g_canvas_class_id = 0;
JSClassID g_context2d_class_id = 0;
JSClassID g_image_class_id = 0;
JSClassID g_style_class_id = 0;

/* --- Helpers --- */

float clamp_unit(float v) {
  if (v < 0.0f) {
    return 0.0f;
  }
  if (v > 1.0f) {
    return 1.0f;
  }
  return v;
}

uint32_t color_to_rgba32(qps::Color c) {
  float r = clamp_unit(c.r);
  float g = clamp_unit(c.g);
  float b = clamp_unit(c.b);
  float a = clamp_unit(c.a);
  uint32_t ri = static_cast<uint32_t>(lroundf(r * 255.0f));
  uint32_t gi = static_cast<uint32_t>(lroundf(g * 255.0f));
  uint32_t bi = static_cast<uint32_t>(lroundf(b * 255.0f));
  uint32_t ai = static_cast<uint32_t>(lroundf(a * 255.0f));
  return (ai << 24) | (ri << 16) | (gi << 8) | bi;
}

/* --- CanvasStyle --- */

void style_finalizer(JSRuntime* rt, JSValue val) {
  (void)rt;
  Style* style = static_cast<Style*>(JS_GetOpaque(val, g_style_class_id));
  if (style != nullptr) {
    StyleDestroy(*style);
    free(style);
  }
}

void ensure_style_class(JSContext* ctx) {
  if (g_style_class_id == 0) {
    JS_NewClassID(&g_style_class_id);
  }
  JSRuntime* rt = JS_GetRuntime(ctx);
  if (!JS_IsRegisteredClass(rt, g_style_class_id)) {
    JSClassDef def = {};
    def.class_name = "CanvasStyle";
    def.finalizer = style_finalizer;
    JS_NewClass(rt, g_style_class_id, &def);
  }
}

JSValue js_style_add_color_stop(JSContext* ctx, JSValueConst this_val, int argc,
                                JSValueConst* argv) {
  if (argc < 2) {
    return JS_ThrowTypeError(ctx,
                             "addColorStop requires 2 "
                             "arguments");
  }
  Style* style =
      static_cast<Style*>(JS_GetOpaque2(ctx, this_val, g_style_class_id));
  if (style == nullptr) {
    return JS_EXCEPTION;
  }
  double offset = 0.0;
  if (JS_ToFloat64(ctx, &offset, argv[0]) != 0) {
    return JS_EXCEPTION;
  }
  qps::JsStrGuard color_str(*ctx, argv[1]);
  if (!color_str.ok()) {
    return JS_EXCEPTION;
  }
  qps::Color color;
  bool ok = qps::TryParseColor(color_str.c_str(), color);
  if (!ok) {
    return JS_ThrowSyntaxError(ctx,
                               "Invalid color string in "
                               "addColorStop");
  }
  if (style->kind == StyleKind::kGradient) {
    bl_gradient_add_stop_rgba32(&style->u.gradient, offset,
                                color_to_rgba32(color));
  }
  return JS_UNDEFINED;
}
JSValue create_style_js_object(JSContext* ctx, const Style* src) {
  ensure_style_class(ctx);
  Style* style = static_cast<Style*>(calloc(1, sizeof(Style)));
  if (style == nullptr) {
    return JS_ThrowOutOfMemory(ctx);
  }
  StyleInitCopy(*style, *src);

  JSValue obj = JS_NewObjectClass(ctx, g_style_class_id);
  if (JS_IsException(obj)) {
    StyleDestroy(*style);
    free(style);
    return obj;
  }
  JS_SetOpaque(obj, style);
  if (style->kind == StyleKind::kGradient) {
    JSValue fn =
        JS_NewCFunction(ctx, js_style_add_color_stop, "addColorStop", 2);
    JS_SetPropertyStr(ctx, obj, "addColorStop", fn);
  }
  return obj;
}

JSValue style_to_js_value(JSContext* ctx, const Style* style) {
  if (style->kind == StyleKind::kColor) {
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
               static_cast<double>(style->u.color.a));
    }
    return JS_NewString(ctx, buf);
  }
  return create_style_js_object(ctx, style);
}

/* --- Image JS class --- */

void image_finalizer(JSRuntime* rt, JSValue val) {
  (void)rt;
  Image* img = static_cast<Image*>(JS_GetOpaque(val, g_image_class_id));
  if (img != nullptr) {
    ImageDestroy(img);
  }
}

JSValue js_image_ctor(JSContext* ctx, JSValueConst new_target, int argc,
                      JSValueConst* argv) {
  int32_t w = 0;
  int32_t h = 0;
  if (argc >= 1 && JS_ToInt32(ctx, &w, argv[0]) != 0) return JS_EXCEPTION;
  if (argc >= 2 && JS_ToInt32(ctx, &h, argv[1]) != 0) return JS_EXCEPTION;

  JSValue proto = JS_GetPropertyStr(ctx, new_target, "prototype");
  if (JS_IsException(proto)) return JS_EXCEPTION;
  JSValue obj = JS_NewObjectProtoClass(ctx, proto, g_image_class_id);
  JS_FreeValue(ctx, proto);
  if (JS_IsException(obj)) return JS_EXCEPTION;

  Image* img = ImageCreate(w, h);
  if (img == nullptr) {
    JS_FreeValue(ctx, obj);
    return JS_ThrowOutOfMemory(ctx);
  }
  JS_SetOpaque(obj, img);
  return obj;
}
JSValue js_image_get_src(JSContext* ctx, JSValueConst this_val) {
  Image* img =
      static_cast<Image*>(JS_GetOpaque2(ctx, this_val, g_image_class_id));
  if (!img) return JS_EXCEPTION;
  return JS_NewString(ctx, ImageGetSrc(*img));
}

JSValue js_image_set_src(JSContext* ctx, JSValueConst this_val,
                         JSValueConst val) {
  Image* img =
      static_cast<Image*>(JS_GetOpaque2(ctx, this_val, g_image_class_id));
  if (!img) return JS_EXCEPTION;
  const char* s = JS_ToCString(ctx, val);
  if (!s) return JS_EXCEPTION;
  ImageSetSrc(*img, s);
  JS_FreeCString(ctx, s);
  return JS_UNDEFINED;
}
JSValue js_image_get_width(JSContext* ctx, JSValueConst this_val) {
  Image* img =
      static_cast<Image*>(JS_GetOpaque2(ctx, this_val, g_image_class_id));
  if (!img) return JS_EXCEPTION;
  return JS_NewInt32(ctx, ImageWidth(*img));
}

JSValue js_image_set_width(JSContext* ctx, JSValueConst this_val,
                           JSValueConst val) {
  Image* img =
      static_cast<Image*>(JS_GetOpaque2(ctx, this_val, g_image_class_id));
  if (!img) return JS_EXCEPTION;
  int32_t w = 0;
  if (JS_ToInt32(ctx, &w, val) != 0) return JS_EXCEPTION;
  ImageSetWidth(*img, w);
  return JS_UNDEFINED;
}
JSValue js_image_get_height(JSContext* ctx, JSValueConst this_val) {
  Image* img =
      static_cast<Image*>(JS_GetOpaque2(ctx, this_val, g_image_class_id));
  if (!img) return JS_EXCEPTION;
  return JS_NewInt32(ctx, ImageHeight(*img));
}

JSValue js_image_set_height(JSContext* ctx, JSValueConst this_val,
                            JSValueConst val) {
  Image* img =
      static_cast<Image*>(JS_GetOpaque2(ctx, this_val, g_image_class_id));
  if (!img) return JS_EXCEPTION;
  int32_t h = 0;
  if (JS_ToInt32(ctx, &h, val) != 0) return JS_EXCEPTION;
  ImageSetHeight(*img, h);
  return JS_UNDEFINED;
}
JSValue js_image_get_natural_width(JSContext* ctx, JSValueConst this_val) {
  Image* img =
      static_cast<Image*>(JS_GetOpaque2(ctx, this_val, g_image_class_id));
  if (!img) return JS_EXCEPTION;
  return JS_NewInt32(ctx, ImageNaturalWidth(*img));
}
JSValue js_image_get_natural_height(JSContext* ctx, JSValueConst this_val) {
  Image* img =
      static_cast<Image*>(JS_GetOpaque2(ctx, this_val, g_image_class_id));
  if (!img) return JS_EXCEPTION;
  return JS_NewInt32(ctx, ImageNaturalHeight(*img));
}
JSValue js_image_get_complete(JSContext* ctx, JSValueConst this_val) {
  Image* img =
      static_cast<Image*>(JS_GetOpaque2(ctx, this_val, g_image_class_id));
  if (!img) return JS_EXCEPTION;
  return JS_NewBool(ctx, ImageComplete(*img));
}

JSValue js_image_get_cross_origin(JSContext* ctx, JSValueConst this_val) {
  Image* img =
      static_cast<Image*>(JS_GetOpaque2(ctx, this_val, g_image_class_id));
  if (!img) return JS_EXCEPTION;
  return JS_NewString(ctx, ImageCrossOrigin(*img));
}
JSValue js_image_set_cross_origin(JSContext* ctx, JSValueConst this_val,
                                  JSValueConst val) {
  Image* img =
      static_cast<Image*>(JS_GetOpaque2(ctx, this_val, g_image_class_id));
  if (!img) return JS_EXCEPTION;
  const char* s = JS_ToCString(ctx, val);
  if (!s) return JS_EXCEPTION;
  ImageSetCrossOrigin(*img, s);
  JS_FreeCString(ctx, s);
  return JS_UNDEFINED;
}
JSValue js_image_add_event_listener(JSContext* ctx, JSValueConst this_val,
                                    int argc, JSValueConst* argv) {
  (void)ctx;
  (void)this_val;
  (void)argc;
  (void)argv;
  return JS_UNDEFINED;
}
JSValue js_image_load(JSContext* ctx, JSValueConst this_val, int argc,
                      JSValueConst* argv) {
  Image* img =
      static_cast<Image*>(JS_GetOpaque2(ctx, this_val, g_image_class_id));
  if (!img) return JS_EXCEPTION;
  if (argc < 1) return JS_NewBool(ctx, 0);
  const char* path = JS_ToCString(ctx, argv[0]);
  if (!path) return JS_EXCEPTION;
  bool ok = ImageLoadFromFile(*img, path);
  JS_FreeCString(ctx, path);
  return JS_NewBool(ctx, ok ? 1 : 0);
}
const JSCFunctionListEntry kImageProtoFuncs[] = {
    JS_CGETSET_DEF("src", js_image_get_src, js_image_set_src),
    JS_CGETSET_DEF("width", js_image_get_width, js_image_set_width),
    JS_CGETSET_DEF("height", js_image_get_height, js_image_set_height),
    JS_CGETSET_DEF("naturalWidth", js_image_get_natural_width, nullptr),
    JS_CGETSET_DEF("naturalHeight", js_image_get_natural_height, nullptr),
    JS_CGETSET_DEF("complete", js_image_get_complete, nullptr),
    JS_CGETSET_DEF("crossOrigin", js_image_get_cross_origin,
                   js_image_set_cross_origin),
    JS_CFUNC_DEF("addEventListener", 2, js_image_add_event_listener),
    JS_CFUNC_DEF("load", 1, js_image_load),
};
JSValue RegisterImageClass(JSContext& ctx) {
  if (g_image_class_id == 0) {
    JS_NewClassID(&g_image_class_id);
  }
  JSRuntime* rt = JS_GetRuntime(&ctx);
  if (!JS_IsRegisteredClass(rt, g_image_class_id)) {
    JSClassDef def = {};
    def.class_name = "Image";
    def.finalizer = image_finalizer;
    JS_NewClass(rt, g_image_class_id, &def);
  }
  JSValue proto = JS_GetClassProto(&ctx, g_image_class_id);
  if (!JS_IsObject(proto)) {
    JS_FreeValue(&ctx, proto);
    proto = JS_NewObject(&ctx);
    JS_SetPropertyFunctionList(&ctx, proto, kImageProtoFuncs,
                               static_cast<int>(sizeof(kImageProtoFuncs) /
                                                sizeof(kImageProtoFuncs[0])));
    JS_SetClassProto(&ctx, g_image_class_id, JS_DupValue(&ctx, proto));
  }
  JSValue ctor = JS_NewCFunction2(&ctx, js_image_ctor, "Image", 2,
                                  JS_CFUNC_constructor, 0);
  JS_SetConstructor(&ctx, ctor, proto);
  JS_FreeValue(&ctx, proto);
  return ctor;
}

/* --- Context2D JS class --- */
void context2d_finalizer(JSRuntime* rt, JSValue val) {
  (void)rt;
  Context* c2d = static_cast<Context*>(JS_GetOpaque(val, g_context2d_class_id));
  if (c2d != nullptr) {
    ContextDestroy(c2d);
  }
}

JSValue js_c2d_ctor(JSContext* ctx, JSValueConst new_target, int argc,
                    JSValueConst* argv) {
  if (argc != 1) {
    return JS_ThrowTypeError(ctx,
                             "CanvasRenderingContext2D requires 1 "
                             "argument");
  }
  Canvas* canvas = JsGetCanvas(*ctx, argv[0]);
  if (canvas == nullptr) {
    return JS_ThrowTypeError(ctx, "Expected HTMLCanvasElement");
  }
  JSValue proto = JS_GetPropertyStr(ctx, new_target, "prototype");
  if (JS_IsException(proto)) return JS_EXCEPTION;
  JSValue obj = JS_NewObjectProtoClass(ctx, proto, g_context2d_class_id);
  JS_FreeValue(ctx, proto);
  if (JS_IsException(obj)) return JS_EXCEPTION;

  Context* c2d = ContextCreate(*canvas);
  if (c2d == nullptr) {
    JS_FreeValue(ctx, obj);
    return JS_ThrowOutOfMemory(ctx);
  }
  JS_SetOpaque(obj, c2d);
  return obj;
}

#define GET_C2D()                                                              \
  Context* c2d = (Context*)JS_GetOpaque2(ctx, this_val, g_context2d_class_id); \
  if (!c2d) return JS_EXCEPTION
JSValue js_c2d_get_fill_style(JSContext* ctx, JSValueConst this_val) {
  GET_C2D();
  Style style;
  ContextGetFillStyle(*c2d, style);
  JSValue ret = style_to_js_value(ctx, &style);
  StyleDestroy(style);
  return ret;
}

JSValue js_c2d_set_fill_style(JSContext* ctx, JSValueConst this_val,
                              JSValueConst val) {
  GET_C2D();
  if (JS_IsString(val)) {
    const char* s = JS_ToCString(ctx, val);
    if (s != nullptr) {
      qps::Color color;
      if (qps::TryParseColor(s, color)) {
        ContextSetFillColor(*c2d, color);
      }
      JS_FreeCString(ctx, s);
    }
  } else if (JS_IsObject(val)) {
    ensure_style_class(ctx);
    Style* style = static_cast<Style*>(JS_GetOpaque(val, g_style_class_id));
    if (style != nullptr) {
      ContextSetFillStyle(*c2d, *style);
    }
  }
  return JS_UNDEFINED;
}
JSValue js_c2d_get_stroke_style(JSContext* ctx, JSValueConst this_val) {
  GET_C2D();
  Style style;
  ContextGetStrokeStyle(*c2d, style);
  JSValue ret = style_to_js_value(ctx, &style);
  StyleDestroy(style);
  return ret;
}

JSValue js_c2d_set_stroke_style(JSContext* ctx, JSValueConst this_val,
                                JSValueConst val) {
  GET_C2D();
  if (JS_IsString(val)) {
    const char* s = JS_ToCString(ctx, val);
    if (s != nullptr) {
      qps::Color color;
      if (qps::TryParseColor(s, color)) {
        ContextSetStrokeColor(*c2d, color);
      }
      JS_FreeCString(ctx, s);
    }
  } else if (JS_IsObject(val)) {
    ensure_style_class(ctx);
    Style* style = static_cast<Style*>(JS_GetOpaque(val, g_style_class_id));
    if (style != nullptr) {
      ContextSetStrokeStyle(*c2d, *style);
    }
  }
  return JS_UNDEFINED;
}
JSValue js_c2d_get_line_width(JSContext* ctx, JSValueConst this_val) {
  GET_C2D();
  return JS_NewFloat64(ctx, ContextGetLineWidth(*c2d));
}

JSValue js_c2d_set_line_width(JSContext* ctx, JSValueConst this_val,
                              JSValueConst val) {
  GET_C2D();
  double v = 0.0;
  if (JS_ToFloat64(ctx, &v, val) != 0) return JS_EXCEPTION;
  ContextSetLineWidth(*c2d, v);
  return JS_UNDEFINED;
}
JSValue js_c2d_get_line_cap(JSContext* ctx, JSValueConst this_val) {
  GET_C2D();
  return JS_NewString(ctx, ContextGetLineCap(*c2d));
}

JSValue js_c2d_set_line_cap(JSContext* ctx, JSValueConst this_val,
                            JSValueConst val) {
  GET_C2D();
  if (JS_IsString(val)) {
    const char* s = JS_ToCString(ctx, val);
    if (s) {
      ContextSetLineCap(*c2d, s);
      JS_FreeCString(ctx, s);
    }
  }
  return JS_UNDEFINED;
}
JSValue js_c2d_get_line_join(JSContext* ctx, JSValueConst this_val) {
  GET_C2D();
  return JS_NewString(ctx, ContextGetLineJoin(*c2d));
}

JSValue js_c2d_set_line_join(JSContext* ctx, JSValueConst this_val,
                             JSValueConst val) {
  GET_C2D();
  if (JS_IsString(val)) {
    const char* s = JS_ToCString(ctx, val);
    if (s) {
      ContextSetLineJoin(*c2d, s);
      JS_FreeCString(ctx, s);
    }
  }
  return JS_UNDEFINED;
}
JSValue js_c2d_get_miter_limit(JSContext* ctx, JSValueConst this_val) {
  GET_C2D();
  return JS_NewFloat64(ctx, ContextGetMiterLimit(*c2d));
}

JSValue js_c2d_set_miter_limit(JSContext* ctx, JSValueConst this_val,
                               JSValueConst val) {
  GET_C2D();
  double v = 0.0;
  if (JS_ToFloat64(ctx, &v, val) != 0) return JS_EXCEPTION;
  ContextSetMiterLimit(*c2d, v);
  return JS_UNDEFINED;
}
JSValue js_c2d_get_line_dash_offset(JSContext* ctx, JSValueConst this_val) {
  GET_C2D();
  return JS_NewFloat64(ctx, ContextGetLineDashOffset(*c2d));
}
JSValue js_c2d_set_line_dash_offset(JSContext* ctx, JSValueConst this_val,
                                    JSValueConst val) {
  GET_C2D();
  double v = 0.0;
  if (JS_ToFloat64(ctx, &v, val) != 0) return JS_EXCEPTION;
  ContextSetLineDashOffset(*c2d, v);
  return JS_UNDEFINED;
}
JSValue js_c2d_get_global_alpha(JSContext* ctx, JSValueConst this_val) {
  GET_C2D();
  return JS_NewFloat64(ctx, ContextGetGlobalAlpha(*c2d));
}

JSValue js_c2d_set_global_alpha(JSContext* ctx, JSValueConst this_val,
                                JSValueConst val) {
  GET_C2D();
  double v = 0.0;
  if (JS_ToFloat64(ctx, &v, val) != 0) return JS_EXCEPTION;
  ContextSetGlobalAlpha(*c2d, v);
  return JS_UNDEFINED;
}
JSValue js_c2d_get_comp_op(JSContext* ctx, JSValueConst this_val) {
  GET_C2D();
  return JS_NewString(ctx, ContextGetGlobalCompositeOperation(*c2d));
}

JSValue js_c2d_set_comp_op(JSContext* ctx, JSValueConst this_val,
                           JSValueConst val) {
  GET_C2D();
  if (JS_IsString(val)) {
    const char* s = JS_ToCString(ctx, val);
    if (s) {
      ContextSetGlobalCompositeOperation(*c2d, s);
      JS_FreeCString(ctx, s);
    }
  }
  return JS_UNDEFINED;
}
JSValue js_c2d_get_font(JSContext* ctx, JSValueConst this_val) {
  GET_C2D();
  return JS_NewString(ctx, ContextGetFont(*c2d));
}

JSValue js_c2d_set_font(JSContext* ctx, JSValueConst this_val,
                        JSValueConst val) {
  GET_C2D();
  if (JS_IsString(val)) {
    const char* s = JS_ToCString(ctx, val);
    if (s) {
      ContextSetFont(*c2d, s);
      JS_FreeCString(ctx, s);
    }
  }
  return JS_UNDEFINED;
}
JSValue js_c2d_get_text_align(JSContext* ctx, JSValueConst this_val) {
  GET_C2D();
  return JS_NewString(ctx, ContextGetTextAlign(*c2d));
}

JSValue js_c2d_set_text_align(JSContext* ctx, JSValueConst this_val,
                              JSValueConst val) {
  GET_C2D();
  if (JS_IsString(val)) {
    const char* s = JS_ToCString(ctx, val);
    if (s) {
      ContextSetTextAlign(*c2d, s);
      JS_FreeCString(ctx, s);
    }
  }
  return JS_UNDEFINED;
}
JSValue js_c2d_get_text_baseline(JSContext* ctx, JSValueConst this_val) {
  GET_C2D();
  return JS_NewString(ctx, ContextGetTextBaseline(*c2d));
}

JSValue js_c2d_set_text_baseline(JSContext* ctx, JSValueConst this_val,
                                 JSValueConst val) {
  GET_C2D();
  if (JS_IsString(val)) {
    const char* s = JS_ToCString(ctx, val);
    if (s) {
      ContextSetTextBaseline(*c2d, s);
      JS_FreeCString(ctx, s);
    }
  }
  return JS_UNDEFINED;
}
JSValue js_c2d_get_direction(JSContext* ctx, JSValueConst this_val) {
  GET_C2D();
  return JS_NewString(ctx, ContextGetDirection(*c2d));
}

JSValue js_c2d_set_direction(JSContext* ctx, JSValueConst this_val,
                             JSValueConst val) {
  GET_C2D();
  if (JS_IsString(val)) {
    const char* s = JS_ToCString(ctx, val);
    if (s) {
      ContextSetDirection(*c2d, s);
      JS_FreeCString(ctx, s);
    }
  }
  return JS_UNDEFINED;
}
JSValue js_c2d_get_letter_spacing(JSContext* ctx, JSValueConst this_val) {
  GET_C2D();
  return JS_NewString(ctx, ContextGetLetterSpacing(*c2d));
}
JSValue js_c2d_set_letter_spacing(JSContext* ctx, JSValueConst this_val,
                                  JSValueConst val) {
  GET_C2D();
  if (JS_IsString(val)) {
    const char* s = JS_ToCString(ctx, val);
    if (s) {
      ContextSetLetterSpacing(*c2d, s);
      JS_FreeCString(ctx, s);
    }
  }
  return JS_UNDEFINED;
}
JSValue js_c2d_get_img_smooth(JSContext* ctx, JSValueConst this_val) {
  GET_C2D();
  return JS_NewBool(ctx, ContextGetImageSmoothingEnabled(*c2d) ? 1 : 0);
}

JSValue js_c2d_set_img_smooth(JSContext* ctx, JSValueConst this_val,
                              JSValueConst val) {
  GET_C2D();
  int b = JS_ToBool(ctx, val);
  if (b < 0) return JS_EXCEPTION;
  ContextSetImageSmoothingEnabled(*c2d, b != 0);
  return JS_UNDEFINED;
}
JSValue js_c2d_get_img_smooth_q(JSContext* ctx, JSValueConst this_val) {
  (void)this_val;
  return JS_NewString(ctx, "low");
}

JSValue js_c2d_set_img_smooth_q(JSContext* ctx, JSValueConst this_val,
                                JSValueConst val) {
  (void)ctx;
  (void)this_val;
  (void)val;
  return JS_UNDEFINED;
}

/* --- Context2D methods --- */
JSValue js_c2d_save(JSContext* ctx, JSValueConst this_val, int argc,
                    JSValueConst* argv) {
  (void)argv;
  GET_C2D();
  if (argc != 0) return JS_ThrowTypeError(ctx, "save takes 0 arguments");
  if (!ContextSave(*c2d)) {
    return JS_ThrowRangeError(ctx, "Canvas save stack depth exceeded");
  }
  return JS_UNDEFINED;
}
JSValue js_c2d_restore(JSContext* ctx, JSValueConst this_val, int argc,
                       JSValueConst* argv) {
  (void)argv;
  GET_C2D();
  if (argc != 0) return JS_ThrowTypeError(ctx, "restore takes 0 arguments");
  ContextRestore(*c2d);
  return JS_UNDEFINED;
}
JSValue js_c2d_scale(JSContext* ctx, JSValueConst this_val, int argc,
                     JSValueConst* argv) {
  GET_C2D();
  if (argc != 2) return JS_ThrowTypeError(ctx, "scale requires 2 arguments");
  double x;
  double y;
  if (JS_ToFloat64(ctx, &x, argv[0]) != 0 ||
      JS_ToFloat64(ctx, &y, argv[1]) != 0) {
    return JS_EXCEPTION;
  }
  ContextScale(*c2d, x, y);
  return JS_UNDEFINED;
}
JSValue js_c2d_rotate(JSContext* ctx, JSValueConst this_val, int argc,
                      JSValueConst* argv) {
  GET_C2D();
  if (argc != 1) return JS_ThrowTypeError(ctx, "rotate requires 1 argument");
  double angle;
  if (JS_ToFloat64(ctx, &angle, argv[0]) != 0) return JS_EXCEPTION;
  ContextRotate(*c2d, angle);
  return JS_UNDEFINED;
}
JSValue js_c2d_translate(JSContext* ctx, JSValueConst this_val, int argc,
                         JSValueConst* argv) {
  GET_C2D();
  if (argc != 2) {
    return JS_ThrowTypeError(ctx, "translate requires 2 arguments");
  }
  double x;
  double y;
  if (JS_ToFloat64(ctx, &x, argv[0]) != 0 ||
      JS_ToFloat64(ctx, &y, argv[1]) != 0) {
    return JS_EXCEPTION;
  }
  ContextTranslate(*c2d, x, y);
  return JS_UNDEFINED;
}
JSValue js_c2d_transform(JSContext* ctx, JSValueConst this_val, int argc,
                         JSValueConst* argv) {
  GET_C2D();
  if (argc != 6) {
    return JS_ThrowTypeError(ctx, "transform requires 6 arguments");
  }
  double v[6];
  for (int i = 0; i < 6; i++) {
    if (JS_ToFloat64(ctx, &v[i], argv[i]) != 0) return JS_EXCEPTION;
  }
  ContextTransform(*c2d, v[0], v[1], v[2], v[3], v[4], v[5]);
  return JS_UNDEFINED;
}
JSValue js_c2d_set_transform(JSContext* ctx, JSValueConst this_val, int argc,
                             JSValueConst* argv) {
  GET_C2D();
  if (argc != 6) {
    return JS_ThrowTypeError(ctx,
                             "setTransform requires 6 "
                             "arguments");
  }
  double v[6];
  for (int i = 0; i < 6; i++) {
    if (JS_ToFloat64(ctx, &v[i], argv[i]) != 0) return JS_EXCEPTION;
  }
  ContextSetTransform(*c2d, v[0], v[1], v[2], v[3], v[4], v[5]);
  return JS_UNDEFINED;
}
JSValue js_c2d_create_linear_grad(JSContext* ctx, JSValueConst this_val,
                                  int argc, JSValueConst* argv) {
  GET_C2D();
  if (argc != 4) {
    return JS_ThrowTypeError(ctx,
                             "createLinearGradient "
                             "requires 4 arguments");
  }
  double v[4];
  for (int i = 0; i < 4; i++) {
    if (JS_ToFloat64(ctx, &v[i], argv[i]) != 0) return JS_EXCEPTION;
  }
  Style style;
  ContextCreateLinearGradient(*c2d, v[0], v[1], v[2], v[3], style);
  JSValue obj = create_style_js_object(ctx, &style);
  StyleDestroy(style);
  return obj;
}
JSValue js_c2d_create_radial_grad(JSContext* ctx, JSValueConst this_val,
                                  int argc, JSValueConst* argv) {
  GET_C2D();
  if (argc != 6) {
    return JS_ThrowTypeError(ctx,
                             "createRadialGradient "
                             "requires 6 arguments");
  }
  double v[6];
  for (int i = 0; i < 6; i++) {
    if (JS_ToFloat64(ctx, &v[i], argv[i]) != 0) return JS_EXCEPTION;
  }
  Style style;
  ContextCreateRadialGradient(*c2d, v[0], v[1], v[2], v[3], v[4], v[5], style);
  JSValue obj = create_style_js_object(ctx, &style);
  StyleDestroy(style);
  return obj;
}
JSValue js_c2d_create_pattern(JSContext* ctx, JSValueConst this_val, int argc,
                              JSValueConst* argv) {
  GET_C2D();
  if (argc < 1 || argc > 2) {
    return JS_ThrowTypeError(ctx,
                             "createPattern requires 1 or 2 "
                             "arguments");
  }
  Canvas* img = JsGetCanvas(*ctx, argv[0]);
  if (img == nullptr) {
    return JS_ThrowTypeError(ctx, "createPattern expects a Canvas");
  }
  const char* rep = "repeat";
  const char* rep_cstr = nullptr;
  if (argc >= 2 && !JS_IsUndefined(argv[1]) && !JS_IsNull(argv[1])) {
    rep_cstr = JS_ToCString(ctx, argv[1]);
    if (!rep_cstr) return JS_EXCEPTION;
    if (rep_cstr[0] != '\0') {
      rep = rep_cstr;
    }
  }
  Style style;
  ContextCreatePattern(*c2d, *img, rep, style);
  if (rep_cstr) JS_FreeCString(ctx, rep_cstr);
  JSValue obj = create_style_js_object(ctx, &style);
  StyleDestroy(style);
  return obj;
}
JSValue js_c2d_clear_rect(JSContext* ctx, JSValueConst this_val, int argc,
                          JSValueConst* argv) {
  GET_C2D();
  if (argc != 4) {
    return JS_ThrowTypeError(ctx, "clearRect requires 4 arguments");
  }
  double v[4];
  for (int i = 0; i < 4; i++) {
    if (JS_ToFloat64(ctx, &v[i], argv[i]) != 0) return JS_EXCEPTION;
  }
  ContextClearRect(*c2d, v[0], v[1], v[2], v[3]);
  return JS_UNDEFINED;
}
JSValue js_c2d_fill_rect(JSContext* ctx, JSValueConst this_val, int argc,
                         JSValueConst* argv) {
  GET_C2D();
  if (argc != 4) return JS_ThrowTypeError(ctx, "fillRect requires 4 arguments");
  double v[4];
  for (int i = 0; i < 4; i++) {
    if (JS_ToFloat64(ctx, &v[i], argv[i]) != 0) return JS_EXCEPTION;
  }
  ContextFillRect(*c2d, v[0], v[1], v[2], v[3]);
  return JS_UNDEFINED;
}
JSValue js_c2d_stroke_rect(JSContext* ctx, JSValueConst this_val, int argc,
                           JSValueConst* argv) {
  GET_C2D();
  if (argc != 4) {
    return JS_ThrowTypeError(ctx, "strokeRect requires 4 arguments");
  }
  double v[4];
  for (int i = 0; i < 4; i++) {
    if (JS_ToFloat64(ctx, &v[i], argv[i]) != 0) return JS_EXCEPTION;
  }
  ContextStrokeRect(*c2d, v[0], v[1], v[2], v[3]);
  return JS_UNDEFINED;
}
JSValue js_c2d_begin_path(JSContext* ctx, JSValueConst this_val, int argc,
                          JSValueConst* argv) {
  (void)argv;
  GET_C2D();
  if (argc != 0) return JS_ThrowTypeError(ctx, "beginPath takes 0 arguments");
  ContextBeginPath(*c2d);
  return JS_UNDEFINED;
}
JSValue js_c2d_close_path(JSContext* ctx, JSValueConst this_val, int argc,
                          JSValueConst* argv) {
  (void)argv;
  GET_C2D();
  if (argc != 0) return JS_ThrowTypeError(ctx, "closePath takes 0 arguments");
  ContextClosePath(*c2d);
  return JS_UNDEFINED;
}
JSValue js_c2d_move_to(JSContext* ctx, JSValueConst this_val, int argc,
                       JSValueConst* argv) {
  GET_C2D();
  if (argc != 2) return JS_ThrowTypeError(ctx, "moveTo requires 2 arguments");
  double x;
  double y;
  if (JS_ToFloat64(ctx, &x, argv[0]) != 0 ||
      JS_ToFloat64(ctx, &y, argv[1]) != 0) {
    return JS_EXCEPTION;
  }
  ContextMoveTo(*c2d, x, y);
  return JS_UNDEFINED;
}
JSValue js_c2d_line_to(JSContext* ctx, JSValueConst this_val, int argc,
                       JSValueConst* argv) {
  GET_C2D();
  if (argc != 2) return JS_ThrowTypeError(ctx, "lineTo requires 2 arguments");
  double x;
  double y;
  if (JS_ToFloat64(ctx, &x, argv[0]) != 0 ||
      JS_ToFloat64(ctx, &y, argv[1]) != 0) {
    return JS_EXCEPTION;
  }
  ContextLineTo(*c2d, x, y);
  return JS_UNDEFINED;
}
JSValue js_c2d_quad_to(JSContext* ctx, JSValueConst this_val, int argc,
                       JSValueConst* argv) {
  GET_C2D();
  if (argc != 4) {
    return JS_ThrowTypeError(ctx, "quadraticCurveTo requires 4 arguments");
  }
  double v[4];
  for (int i = 0; i < 4; i++) {
    if (JS_ToFloat64(ctx, &v[i], argv[i]) != 0) return JS_EXCEPTION;
  }
  ContextQuadraticCurveTo(*c2d, v[0], v[1], v[2], v[3]);
  return JS_UNDEFINED;
}
JSValue js_c2d_bezier_to(JSContext* ctx, JSValueConst this_val, int argc,
                         JSValueConst* argv) {
  GET_C2D();
  if (argc != 6) {
    return JS_ThrowTypeError(ctx, "bezierCurveTo requires 6 arguments");
  }
  double v[6];
  for (int i = 0; i < 6; i++) {
    if (JS_ToFloat64(ctx, &v[i], argv[i]) != 0) return JS_EXCEPTION;
  }
  ContextBezierCurveTo(*c2d, v[0], v[1], v[2], v[3], v[4], v[5]);
  return JS_UNDEFINED;
}
JSValue js_c2d_arc_to(JSContext* ctx, JSValueConst this_val, int argc,
                      JSValueConst* argv) {
  GET_C2D();
  if (argc != 5) return JS_ThrowTypeError(ctx, "arcTo requires 5 arguments");
  double v[5];
  for (int i = 0; i < 5; i++) {
    if (JS_ToFloat64(ctx, &v[i], argv[i]) != 0) return JS_EXCEPTION;
  }
  if (!ContextArcTo(*c2d, v[0], v[1], v[2], v[3], v[4])) {
    return JS_ThrowRangeError(ctx, "arcTo radius must be non-negative");
  }
  return JS_UNDEFINED;
}
JSValue js_c2d_rect(JSContext* ctx, JSValueConst this_val, int argc,
                    JSValueConst* argv) {
  GET_C2D();
  if (argc != 4) return JS_ThrowTypeError(ctx, "rect requires 4 arguments");
  double v[4];
  for (int i = 0; i < 4; i++) {
    if (JS_ToFloat64(ctx, &v[i], argv[i]) != 0) return JS_EXCEPTION;
  }
  ContextRect(*c2d, v[0], v[1], v[2], v[3]);
  return JS_UNDEFINED;
}
JSValue js_c2d_arc(JSContext* ctx, JSValueConst this_val, int argc,
                   JSValueConst* argv) {
  GET_C2D();
  if (argc < 5 || argc > 6) {
    return JS_ThrowTypeError(ctx, "arc requires 5 or 6 arguments");
  }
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
  if (!ContextArc(*c2d, v[0], v[1], v[2], v[3], v[4], acw)) {
    return JS_ThrowRangeError(ctx, "arc radius must be non-negative");
  }
  return JS_UNDEFINED;
}
JSValue js_c2d_fill(JSContext* ctx, JSValueConst this_val, int argc,
                    JSValueConst* argv) {
  GET_C2D();
  if (argc > 1) return JS_ThrowTypeError(ctx, "fill takes 0 or 1 arguments");
  if (argc == 1) {
    const char* rule = JS_ToCString(ctx, argv[0]);
    if (!rule) return JS_EXCEPTION;
    ContextFill(*c2d, rule);
    JS_FreeCString(ctx, rule);
  } else {
    ContextFill(*c2d, nullptr);
  }
  return JS_UNDEFINED;
}
JSValue js_c2d_stroke(JSContext* ctx, JSValueConst this_val, int argc,
                      JSValueConst* argv) {
  (void)argv;
  GET_C2D();
  if (argc != 0) return JS_ThrowTypeError(ctx, "stroke takes 0 arguments");
  ContextStroke(*c2d);
  return JS_UNDEFINED;
}
JSValue js_c2d_clip(JSContext* ctx, JSValueConst this_val, int argc,
                    JSValueConst* argv) {
  GET_C2D();
  if (argc > 1) return JS_ThrowTypeError(ctx, "clip takes 0 or 1 arguments");
  if (argc == 1) {
    const char* rule = JS_ToCString(ctx, argv[0]);
    if (!rule) return JS_EXCEPTION;
    ContextClip(*c2d, rule);
    JS_FreeCString(ctx, rule);
  } else {
    ContextClip(*c2d, nullptr);
  }
  return JS_UNDEFINED;
}
JSValue js_c2d_is_point_in_path(JSContext* ctx, JSValueConst this_val, int argc,
                                JSValueConst* argv) {
  GET_C2D();
  if (argc < 2 || argc > 3) {
    return JS_ThrowTypeError(ctx,
                             "isPointInPath requires 2 or 3 "
                             "arguments");
  }
  double x;
  double y;
  if (JS_ToFloat64(ctx, &x, argv[0]) != 0 ||
      JS_ToFloat64(ctx, &y, argv[1]) != 0) {
    return JS_EXCEPTION;
  }
  bool res;
  if (argc == 3) {
    const char* rule = JS_ToCString(ctx, argv[2]);
    if (!rule) return JS_EXCEPTION;
    res = ContextIsPointInPath(*c2d, x, y, rule);
    JS_FreeCString(ctx, rule);
  } else {
    res = ContextIsPointInPath(*c2d, x, y, nullptr);
  }
  return JS_NewBool(ctx, res ? 1 : 0);
}
JSValue js_c2d_fill_text(JSContext* ctx, JSValueConst this_val, int argc,
                         JSValueConst* argv) {
  GET_C2D();
  if (argc < 3 || argc > 4) {
    return JS_ThrowTypeError(ctx, "fillText requires 3 or 4 arguments");
  }
  qps::JsStrGuard text(*ctx, argv[0]);
  if (!text.ok()) return JS_EXCEPTION;
  double x;
  double y;
  double mw = 0.0;
  bool has_mw = false;
  if (JS_ToFloat64(ctx, &x, argv[1]) != 0 ||
      JS_ToFloat64(ctx, &y, argv[2]) != 0) {
    return JS_EXCEPTION;
  }
  if (argc == 4 && !JS_IsUndefined(argv[3])) {
    if (JS_ToFloat64(ctx, &mw, argv[3]) != 0) {
      return JS_EXCEPTION;
    }
    has_mw = true;
  }
  ContextFillText(*c2d, text.c_str(), x, y, has_mw, mw);
  return JS_UNDEFINED;
}
JSValue js_c2d_stroke_text(JSContext* ctx, JSValueConst this_val, int argc,
                           JSValueConst* argv) {
  GET_C2D();
  if (argc < 3 || argc > 4) {
    return JS_ThrowTypeError(ctx,
                             "strokeText requires 3 or 4 "
                             "arguments");
  }
  qps::JsStrGuard text(*ctx, argv[0]);
  if (!text.ok()) return JS_EXCEPTION;
  double x;
  double y;
  double mw = 0.0;
  bool has_mw = false;
  if (JS_ToFloat64(ctx, &x, argv[1]) != 0 ||
      JS_ToFloat64(ctx, &y, argv[2]) != 0) {
    return JS_EXCEPTION;
  }
  if (argc == 4 && !JS_IsUndefined(argv[3])) {
    if (JS_ToFloat64(ctx, &mw, argv[3]) != 0) {
      return JS_EXCEPTION;
    }
    has_mw = true;
  }
  ContextStrokeText(*c2d, text.c_str(), x, y, has_mw, mw);
  return JS_UNDEFINED;
}
JSValue js_c2d_measure_text(JSContext* ctx, JSValueConst this_val, int argc,
                            JSValueConst* argv) {
  GET_C2D();
  if (argc != 1) {
    return JS_ThrowTypeError(ctx, "measureText requires 1 argument");
  }
  qps::JsStrGuard text(*ctx, argv[0]);
  if (!text.ok()) return JS_EXCEPTION;
  TextMetrics m = ContextMeasureText(*c2d, text.c_str());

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
JSValue js_c2d_draw_image(JSContext* ctx, JSValueConst this_val, int argc,
                          JSValueConst* argv) {
  GET_C2D();
  if (argc < 1) return JS_ThrowTypeError(ctx, "drawImage requires arguments");

  const BLImageCore* src_img = nullptr;
  Canvas* cvs = JsGetCanvas(*ctx, argv[0]);
  if (cvs != nullptr) {
    src_img = CanvasSurfaceConst(*cvs);
  } else {
    Image* img = JsGetImage(*ctx, argv[0]);
    if (img != nullptr) {
      src_img = &img->surface;
    }
  }
  if (src_img == nullptr) {
    return JS_ThrowTypeError(ctx, "drawImage expects Canvas or Image");
  }

  if (argc == 3) {
    double dx;
    double dy;
    if (JS_ToFloat64(ctx, &dx, argv[1]) != 0 ||
        JS_ToFloat64(ctx, &dy, argv[2]) != 0) {
      return JS_EXCEPTION;
    }
    ContextDrawImageXy(*c2d, *src_img, dx, dy);
  } else if (argc == 5) {
    double v[4];
    for (int i = 0; i < 4; i++) {
      if (JS_ToFloat64(ctx, &v[i], argv[1 + i]) != 0) return JS_EXCEPTION;
    }
    BLRect dst = {v[0], v[1], v[2], v[3]};
    ContextDrawImageRect(*c2d, *src_img, dst);
  } else if (argc == 9) {
    double v[8];
    for (int i = 0; i < 8; i++) {
      if (JS_ToFloat64(ctx, &v[i], argv[1 + i]) != 0) return JS_EXCEPTION;
    }
    BLRectI src = {static_cast<int>(v[0]), static_cast<int>(v[1]),
                   static_cast<int>(v[2]), static_cast<int>(v[3])};
    BLRect dst = {v[4], v[5], v[6], v[7]};
    ContextDrawImageSub(*c2d, *src_img, dst, src);
  } else {
    return JS_ThrowTypeError(ctx,
                             "drawImage expects 3, 5, or 9 "
                             "arguments");
  }
  return JS_UNDEFINED;
}
qps::JsCtx& wrap_js_ctx(JSContext* ctx) {
  return *reinterpret_cast<qps::JsCtx*>(ctx);
}

JSValue unwrap_js_val(qps::JsVal v) {
  JSValue out;
  memcpy(&out, &v, sizeof(out));
  return out;
}

const qps::JsVal* wrap_js_argv(JSValueConst* argv) {
  static_assert(sizeof(qps::JsVal) == sizeof(JSValueConst),
                "JsVal layout must match JSValueConst");
  return reinterpret_cast<const qps::JsVal*>(argv);
}

JSValue js_c2d_create_image_data(JSContext* ctx, JSValueConst this_val,
                                 int argc, JSValueConst* argv) {
  (void)this_val;
  return unwrap_js_val(qps::FacadeC2dCreateImageData(wrap_js_ctx(ctx), argc,
                                                     wrap_js_argv(argv)));
}
JSValue js_c2d_get_image_data(JSContext* ctx, JSValueConst this_val, int argc,
                              JSValueConst* argv) {
  GET_C2D();
  if (argc < 4) {
    return JS_ThrowTypeError(ctx,
                             "getImageData requires 4 "
                             "arguments");
  }
  double dsx;
  double dsy;
  double dsw;
  double dsh;
  if (JS_ToFloat64(ctx, &dsx, argv[0]) != 0 ||
      JS_ToFloat64(ctx, &dsy, argv[1]) != 0 ||
      JS_ToFloat64(ctx, &dsw, argv[2]) != 0 ||
      JS_ToFloat64(ctx, &dsh, argv[3]) != 0) {
    return JS_EXCEPTION;
  }
  int sx = static_cast<int>(dsx);
  int sy = static_cast<int>(dsy);
  int sw = static_cast<int>(fabs(dsw));
  int sh = static_cast<int>(fabs(dsh));
  if (sw <= 0 || sh <= 0) {
    return JS_ThrowRangeError(ctx, "Invalid getImageData dimensions");
  }

  ImageData buf = ContextGetImageData(*c2d, sx, sy, sw, sh);
  qps::OwnedBuf<uint8_t> buf_guard(buf.data);
  size_t length = static_cast<size_t>(sw) * static_cast<size_t>(sh) * 4u;
  qps::JsValGuard len_val(*ctx, JS_NewInt32(ctx, static_cast<int32_t>(length)));
  JSValue len_arg = len_val.get();
  qps::JsValGuard ta(*ctx,
                     JS_NewTypedArray(ctx, 1, &len_arg, JS_TYPED_ARRAY_UINT8C));
  if (ta.is_exception()) {
    return JS_EXCEPTION;
  }

  size_t byte_offset = 0;
  size_t byte_length = 0;
  size_t bpe = 0;
  qps::JsValGuard ab(*ctx, JS_GetTypedArrayBuffer(ctx, ta.get(), &byte_offset,
                                                  &byte_length, &bpe));
  if (!ab.is_exception()) {
    size_t ab_size = 0;
    uint8_t* raw = JS_GetArrayBuffer(ctx, &ab_size, ab.get());
    if (raw != nullptr && buf.data != nullptr) {
      size_t copy_len = buf.data_len < byte_length ? buf.data_len : byte_length;
      memcpy(raw + byte_offset, buf.data, copy_len);
    }
  }

  JSValue img_data = JS_NewObject(ctx);
  JS_SetPropertyStr(ctx, img_data, "width", JS_NewInt32(ctx, sw));
  JS_SetPropertyStr(ctx, img_data, "height", JS_NewInt32(ctx, sh));
  JS_SetPropertyStr(ctx, img_data, "data", ta.release());
  return img_data;
}
JSValue js_c2d_put_image_data(JSContext* ctx, JSValueConst this_val, int argc,
                              JSValueConst* argv) {
  GET_C2D();
  if (argc < 3) {
    return JS_ThrowTypeError(ctx,
                             "putImageData requires at least 3 "
                             "arguments");
  }
  double ddx;
  double ddy;
  if (JS_ToFloat64(ctx, &ddx, argv[1]) != 0 ||
      JS_ToFloat64(ctx, &ddy, argv[2]) != 0) {
    return JS_EXCEPTION;
  }
  int dx = static_cast<int>(ddx);
  int dy = static_cast<int>(ddy);

  int32_t w = 0;
  int32_t h = 0;
  {
    qps::JsValGuard wv(*ctx, JS_GetPropertyStr(ctx, argv[0], "width"));
    qps::JsValGuard hv(*ctx, JS_GetPropertyStr(ctx, argv[0], "height"));
    JS_ToInt32(ctx, &w, wv.get());
    JS_ToInt32(ctx, &h, hv.get());
  }
  qps::JsValGuard data_arr(*ctx, JS_GetPropertyStr(ctx, argv[0], "data"));

  if (w <= 0 || h <= 0) {
    return JS_UNDEFINED;
  }

  BLRectI dirty = {0, 0, w, h};
  if (argc >= 7) {
    double v[4];
    for (int i = 0; i < 4; i++) {
      if (JS_ToFloat64(ctx, &v[i], argv[3 + i]) != 0) {
        return JS_EXCEPTION;
      }
    }
    dirty.x = static_cast<int>(v[0]);
    dirty.y = static_cast<int>(v[1]);
    dirty.w = static_cast<int>(v[2]);
    dirty.h = static_cast<int>(v[3]);
  }

  size_t byte_offset = 0;
  size_t byte_length = 0;
  size_t bpe = 0;
  qps::JsValGuard ab(*ctx,
                     JS_GetTypedArrayBuffer(ctx, data_arr.get(), &byte_offset,
                                            &byte_length, &bpe));
  if (!ab.is_exception()) {
    size_t ab_size = 0;
    uint8_t* raw = JS_GetArrayBuffer(ctx, &ab_size, ab.get());
    if (raw != nullptr) {
      ImageData buf;
      buf.width = w;
      buf.height = h;
      buf.data = raw + byte_offset;
      buf.data_len = byte_length;
      ContextPutImageData(*c2d, buf, dx, dy, &dirty);
    }
  }
  return JS_UNDEFINED;
}
JSValue js_c2d_set_line_dash(JSContext* ctx, JSValueConst this_val, int argc,
                             JSValueConst* argv) {
  GET_C2D();
  return unwrap_js_val(qps::FacadeC2dSetLineDash(
      wrap_js_ctx(ctx), *reinterpret_cast<qps::Context2dHandle*>(c2d), argc,
      wrap_js_argv(argv)));
}
JSValue js_c2d_get_line_dash(JSContext* ctx, JSValueConst this_val, int argc,
                             JSValueConst* argv) {
  (void)argv;
  GET_C2D();
  return unwrap_js_val(qps::FacadeC2dGetLineDash(
      wrap_js_ctx(ctx), *reinterpret_cast<const qps::Context2dHandle*>(c2d),
      argc));
}
const JSCFunctionListEntry kContext2dProtoFuncs[] = {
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
JSValue RegisterContext2dClass(JSContext& ctx) {
  if (g_context2d_class_id == 0) {
    JS_NewClassID(&g_context2d_class_id);
  }
  JSRuntime* rt = JS_GetRuntime(&ctx);
  if (!JS_IsRegisteredClass(rt, g_context2d_class_id)) {
    JSClassDef def = {};
    def.class_name = "CanvasRenderingContext2D";
    def.finalizer = context2d_finalizer;
    JS_NewClass(rt, g_context2d_class_id, &def);
  }
  JSValue proto = JS_GetClassProto(&ctx, g_context2d_class_id);
  if (!JS_IsObject(proto)) {
    JS_FreeValue(&ctx, proto);
    proto = JS_NewObject(&ctx);
    JS_SetPropertyFunctionList(
        &ctx, proto, kContext2dProtoFuncs,
        static_cast<int>(sizeof(kContext2dProtoFuncs) /
                         sizeof(kContext2dProtoFuncs[0])));
    JS_SetClassProto(&ctx, g_context2d_class_id, JS_DupValue(&ctx, proto));
  }
  JSValue ctor = JS_NewCFunction2(&ctx, js_c2d_ctor, "CanvasRenderingContext2D",
                                  1, JS_CFUNC_constructor, 0);
  JS_SetConstructor(&ctx, ctor, proto);
  JS_FreeValue(&ctx, proto);
  return ctor;
}

/* --- Canvas JS class --- */
void canvas_finalizer(JSRuntime* rt, JSValue val) {
  (void)rt;
  Canvas* cvs = static_cast<Canvas*>(JS_GetOpaque(val, g_canvas_class_id));
  if (cvs != nullptr) {
    CanvasDestroy(cvs);
  }
}

JSValue js_canvas_ctor(JSContext* ctx, JSValueConst new_target, int argc,
                       JSValueConst* argv) {
  int32_t width = 0;
  int32_t height = 0;
  if (argc >= 1 && JS_ToInt32(ctx, &width, argv[0]) != 0) return JS_EXCEPTION;
  if (argc >= 2 && JS_ToInt32(ctx, &height, argv[1]) != 0) return JS_EXCEPTION;

  Canvas* cvs = CanvasCreate(width, height);
  if (cvs == nullptr) {
    return JS_ThrowRangeError(ctx, "Invalid canvas dimensions");
  }

  JSValue proto = JS_GetPropertyStr(ctx, new_target, "prototype");
  if (JS_IsException(proto)) {
    CanvasDestroy(cvs);
    return JS_EXCEPTION;
  }
  JSValue obj = JS_NewObjectProtoClass(ctx, proto, g_canvas_class_id);
  JS_FreeValue(ctx, proto);
  if (JS_IsException(obj)) {
    CanvasDestroy(cvs);
    return JS_EXCEPTION;
  }
  JS_SetOpaque(obj, cvs);
  return obj;
}
JSValue js_create_canvas(JSContext* ctx, JSValueConst this_val, int argc,
                         JSValueConst* argv) {
  (void)this_val;
  qps::LogDebug("createCanvas");
  int32_t width = 300;
  int32_t height = 150;
  if (argc >= 1 && !JS_IsUndefined(argv[0])) {
    if (JS_ToInt32(ctx, &width, argv[0]) != 0) return JS_EXCEPTION;
  }
  if (argc >= 2 && !JS_IsUndefined(argv[1])) {
    if (JS_ToInt32(ctx, &height, argv[1]) != 0) return JS_EXCEPTION;
  }
  Canvas* cvs = CanvasCreate(width, height);
  if (cvs == nullptr) {
    return JS_ThrowRangeError(ctx, "Invalid canvas dimensions");
  }
  JSValue obj = JS_NewObjectClass(ctx, g_canvas_class_id);
  if (JS_IsException(obj)) {
    CanvasDestroy(cvs);
    return JS_EXCEPTION;
  }
  JS_SetOpaque(obj, cvs);
  return obj;
}

#define GET_CVS()                                                         \
  Canvas* cvs = (Canvas*)JS_GetOpaque2(ctx, this_val, g_canvas_class_id); \
  if (!cvs) return JS_EXCEPTION
JSValue js_canvas_get_context(JSContext* ctx, JSValueConst this_val, int argc,
                              JSValueConst* argv) {
  GET_CVS();
  qps::LogDebug("getContext");
  if (argc < 1) return JS_NULL;
  {
    qps::JsStrGuard kind(*ctx, argv[0]);
    if (!kind.ok()) return JS_EXCEPTION;
    if (strcmp(kind.c_str(), "2d") != 0) return JS_NULL;
  }

  qps::JsValGuard cached(*ctx, JS_GetPropertyStr(ctx, this_val, "_context2d"));
  if (!cached.is_undefined() && !cached.is_null()) {
    return cached.release();
  }

  Context* c2d = ContextCreate(*cvs);
  if (c2d == nullptr) return JS_ThrowOutOfMemory(ctx);
  JSValue obj = JS_NewObjectClass(ctx, g_context2d_class_id);
  if (JS_IsException(obj)) {
    ContextDestroy(c2d);
    return JS_EXCEPTION;
  }
  JS_SetOpaque(obj, c2d);

  JS_DefinePropertyValueStr(ctx, obj, "canvas", JS_DupValue(ctx, this_val),
                            JS_PROP_ENUMERABLE | JS_PROP_CONFIGURABLE);
  JS_SetPropertyStr(ctx, this_val, "_context2d", JS_DupValue(ctx, obj));
  return obj;
}
JSValue js_canvas_get_width(JSContext* ctx, JSValueConst this_val) {
  GET_CVS();
  return JS_NewInt32(ctx, CanvasWidth(*cvs));
}

JSValue js_canvas_set_width(JSContext* ctx, JSValueConst this_val,
                            JSValueConst val) {
  GET_CVS();
  int32_t w = 0;
  if (JS_ToInt32(ctx, &w, val) != 0) return JS_EXCEPTION;
  CanvasSetWidth(*cvs, w);
  return JS_UNDEFINED;
}
JSValue js_canvas_get_height(JSContext* ctx, JSValueConst this_val) {
  GET_CVS();
  return JS_NewInt32(ctx, CanvasHeight(*cvs));
}

JSValue js_canvas_set_height(JSContext* ctx, JSValueConst this_val,
                             JSValueConst val) {
  GET_CVS();
  int32_t h = 0;
  if (JS_ToInt32(ctx, &h, val) != 0) return JS_EXCEPTION;
  CanvasSetHeight(*cvs, h);
  return JS_UNDEFINED;
}
JSValue js_canvas_get_type(JSContext* ctx, JSValueConst this_val) {
  (void)this_val;
  return JS_NewString(ctx, "image");
}

JSValue js_canvas_set_type(JSContext* ctx, JSValueConst this_val,
                           JSValueConst val) {
  (void)ctx;
  (void)this_val;
  (void)val;
  return JS_UNDEFINED;
}
JSValue js_canvas_to_data_url(JSContext* ctx, JSValueConst this_val, int argc,
                              JSValueConst* argv) {
  GET_CVS();
  return unwrap_js_val(qps::FacadeCanvasToDataUrl(
      wrap_js_ctx(ctx), *reinterpret_cast<const qps::CanvasHandle*>(cvs), argc,
      wrap_js_argv(argv)));
}
JSValue js_canvas_write(JSContext* ctx, JSValueConst this_val, int argc,
                        JSValueConst* argv) {
  GET_CVS();
  return unwrap_js_val(qps::FacadeCanvasWrite(
      wrap_js_ctx(ctx), *reinterpret_cast<const qps::CanvasHandle*>(cvs), argc,
      wrap_js_argv(argv)));
}
JSValue js_canvas_get_attr(JSContext* ctx, JSValueConst this_val, int argc,
                           JSValueConst* argv) {
  GET_CVS();
  if (argc != 1) {
    return JS_ThrowTypeError(ctx, "getAttribute requires 1 argument");
  }
  qps::JsStrGuard attr(*ctx, argv[0]);
  if (!attr.ok()) return JS_EXCEPTION;
  const char* v = CanvasGetAttribute(*cvs, attr.c_str());
  return JS_NewString(ctx, v);
}
JSValue js_canvas_has_attr(JSContext* ctx, JSValueConst this_val, int argc,
                           JSValueConst* argv) {
  GET_CVS();
  if (argc != 1) {
    return JS_ThrowTypeError(ctx, "hasAttribute requires 1 argument");
  }
  qps::JsStrGuard attr(*ctx, argv[0]);
  if (!attr.ok()) return JS_EXCEPTION;
  bool v = CanvasHasAttribute(*cvs, attr.c_str());
  return JS_NewBool(ctx, v ? 1 : 0);
}
JSValue js_canvas_add_event_listener(JSContext* ctx, JSValueConst this_val,
                                     int argc, JSValueConst* argv) {
  (void)ctx;
  (void)this_val;
  (void)argc;
  (void)argv;
  return JS_UNDEFINED;
}
JSValue js_canvas_get_style(JSContext* ctx, JSValueConst this_val) {
  (void)this_val;
  return JS_NewObject(ctx);
}

JSValue js_canvas_set_style(JSContext* ctx, JSValueConst this_val,
                            JSValueConst val) {
  (void)this_val;
  (void)val;
  return JS_ThrowInternalError(ctx, "Unimplemented");
}
JSValue js_canvas_get_owner_doc(JSContext* ctx, JSValueConst this_val) {
  (void)this_val;
  qps::JsValGuard global(*ctx, JS_GetGlobalObject(ctx));
  qps::JsValGuard self(*ctx, JS_GetPropertyStr(ctx, global.get(), "self"));
  return JS_GetPropertyStr(ctx, self.get(), "document");
}

JSValue js_canvas_set_owner_doc(JSContext* ctx, JSValueConst this_val,
                                JSValueConst val) {
  (void)this_val;
  (void)val;
  return JS_ThrowInternalError(ctx, "Unimplemented");
}
const JSCFunctionListEntry kCanvasProtoFuncs[] = {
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
JSValue RegisterCanvasClass(JSContext& ctx) {
  if (g_canvas_class_id == 0) {
    JS_NewClassID(&g_canvas_class_id);
  }
  JSRuntime* rt = JS_GetRuntime(&ctx);
  if (!JS_IsRegisteredClass(rt, g_canvas_class_id)) {
    JSClassDef def = {};
    def.class_name = "HTMLCanvasElement";
    def.finalizer = canvas_finalizer;
    JS_NewClass(rt, g_canvas_class_id, &def);
  }
  JSValue proto = JS_GetClassProto(&ctx, g_canvas_class_id);
  if (!JS_IsObject(proto)) {
    JS_FreeValue(&ctx, proto);
    proto = JS_NewObject(&ctx);
    JS_SetPropertyFunctionList(&ctx, proto, kCanvasProtoFuncs,
                               static_cast<int>(sizeof(kCanvasProtoFuncs) /
                                                sizeof(kCanvasProtoFuncs[0])));
    JS_SetClassProto(&ctx, g_canvas_class_id, JS_DupValue(&ctx, proto));
  }
  JSValue ctor = JS_NewCFunction2(&ctx, js_canvas_ctor, "HTMLCanvasElement", 3,
                                  JS_CFUNC_constructor, 0);
  JS_SetConstructor(&ctx, ctor, proto);
  JS_FreeValue(&ctx, proto);
  return ctor;
}

JSValue NewCreateCanvasFn(JSContext& ctx) {
  return JS_NewCFunction(&ctx, js_create_canvas, "createCanvas", 3);
}

/* --- Native 'canvas' ES module --- */
int canvas_module_init(JSContext* ctx, JSModuleDef* m) {
  JSValue canvas_ctor = RegisterCanvasClass(*ctx);
  JS_SetModuleExport(ctx, m, "Canvas", canvas_ctor);

  JSValue c2d_ctor = RegisterContext2dClass(*ctx);
  JS_SetModuleExport(ctx, m, "CanvasRenderingContext2D", c2d_ctor);

  JSValue img_ctor = RegisterImageClass(*ctx);
  JS_SetModuleExport(ctx, m, "Image", img_ctor);

  JSValue create_canvas = NewCreateCanvasFn(*ctx);
  JS_SetModuleExport(ctx, m, "createCanvas", create_canvas);
  return 0;
}
void RegisterCanvasModule(JSContext& ctx) {
  JSModuleDef* m = JS_NewCModule(&ctx, "canvas", canvas_module_init);
  if (m != nullptr) {
    JS_AddModuleExport(&ctx, m, "Canvas");
    JS_AddModuleExport(&ctx, m, "CanvasRenderingContext2D");
    JS_AddModuleExport(&ctx, m, "Image");
    JS_AddModuleExport(&ctx, m, "createCanvas");
  }
}

Canvas* JsGetCanvas(JSContext& ctx, JSValueConst val) {
  (void)ctx;
  if (g_canvas_class_id == 0) return nullptr;
  return static_cast<Canvas*>(JS_GetOpaque(val, g_canvas_class_id));
}

Context* JsGetContext2d(JSContext& ctx, JSValueConst val) {
  (void)ctx;
  if (g_context2d_class_id == 0) return nullptr;
  return static_cast<Context*>(JS_GetOpaque(val, g_context2d_class_id));
}

Image* JsGetImage(JSContext& ctx, JSValueConst val) {
  (void)ctx;
  if (g_image_class_id == 0) return nullptr;
  return static_cast<Image*>(JS_GetOpaque(val, g_image_class_id));
}

}  // namespace qps
