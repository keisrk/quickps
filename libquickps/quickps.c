#include <libquickps/logger.h>
#include <libquickps/quickps.h>
#include <paperjs/paper.h>

#include <limits.h>
#include <stdlib.h>
#include <string.h>

void qps_dump_error(JSContext *ctx, FILE *out) {
  if (ctx == NULL || out == NULL) {
    return;
  }
  JSValue exc = JS_GetException(ctx);
  if (JS_IsNull(exc) || JS_IsUndefined(exc)) {
    JS_FreeValue(ctx, exc);
    return;
  }
  const char *str = JS_ToCString(ctx, exc);
  if (str != NULL) {
    fprintf(out, "%s\n", str);
    JS_FreeCString(ctx, str);
  }
  if (JS_IsError(ctx, exc)) {
    JSValue stack = JS_GetPropertyStr(ctx, exc, "stack");
    if (!JS_IsUndefined(stack)) {
      const char *s = JS_ToCString(ctx, stack);
      if (s != NULL) {
        fprintf(out, "%s\n", s);
        JS_FreeCString(ctx, s);
      }
    }
    JS_FreeValue(ctx, stack);
  }
  JS_FreeValue(ctx, exc);
}

static bool load_paper_module(qps_t *qps) {
  size_t bc_len = 0;
  const uint8_t *bc = paper_get_bytecode(&bc_len);
  JSValue mod_val =
      JS_ReadObject(qps->ctx, bc, bc_len, JS_READ_OBJ_BYTECODE);
  if (JS_IsException(mod_val)) {
    return false;
  }

  if (JS_ResolveModule(qps->ctx, mod_val) < 0) {
    JS_FreeValue(qps->ctx, mod_val);
    return false;
  }

  JSModuleDef *m = (JSModuleDef *)JS_VALUE_GET_PTR(mod_val);
  JSValue eval_ret = JS_EvalFunction(qps->ctx, mod_val);
  if (JS_IsException(eval_ret)) {
    JS_FreeValue(qps->ctx, eval_ret);
    return false;
  }
  JS_FreeValue(qps->ctx, eval_ret);

  JSValue ns = JS_GetModuleNamespace(qps->ctx, m);
  if (JS_IsException(ns)) {
    return false;
  }

  JSValue paper = JS_GetPropertyStr(qps->ctx, ns, "default");
  JS_FreeValue(qps->ctx, ns);
  if (JS_IsException(paper)) {
    return false;
  }

  qps->paper = paper;
  return true;
}

bool qps_init(qps_t *qps) {
  if (qps == NULL) {
    return false;
  }
  memset(qps, 0, sizeof(*qps));
  qps->paper = JS_UNDEFINED;
  qps->canvas_ctor = JS_UNDEFINED;
  qps->c2d_ctor = JS_UNDEFINED;
  qps->create_canvas_fn = JS_UNDEFINED;

  qps->rt = JS_NewRuntime();
  if (qps->rt == NULL) {
    return false;
  }
  qps->ctx = JS_NewContext(qps->rt);
  if (qps->ctx == NULL) {
    JS_FreeRuntime(qps->rt);
    qps->rt = NULL;
    return false;
  }

  qps_register_canvas_module(qps->ctx);

  if (!load_paper_module(qps)) {
    qps_terminate(qps);
    return false;
  }

  qps->canvas_ctor = qps_register_canvas_class(qps->ctx);
  qps->create_canvas_fn = qps_new_create_canvas_fn(qps->ctx);
  qps->c2d_ctor = qps_register_context2d_class(qps->ctx);

  /* Ensure window.HTMLCanvasElement points to our canvas constructor. */
  JSValue global = JS_GetGlobalObject(qps->ctx);
  JSValue self = JS_GetPropertyStr(qps->ctx, global, "self");
  JSValue window = JS_GetPropertyStr(qps->ctx, self, "window");
  if (JS_IsObject(window)) {
    JS_SetPropertyStr(qps->ctx, window, "HTMLCanvasElement",
                      JS_DupValue(qps->ctx, qps->canvas_ctor));
  }
  JS_FreeValue(qps->ctx, window);
  JS_FreeValue(qps->ctx, self);
  JS_FreeValue(qps->ctx, global);

  return true;
}

void qps_terminate(qps_t *qps) {
  if (qps == NULL) {
    return;
  }
  if (qps->ctx != NULL) {
    JS_FreeValue(qps->ctx, qps->create_canvas_fn);
    JS_FreeValue(qps->ctx, qps->c2d_ctor);
    JS_FreeValue(qps->ctx, qps->canvas_ctor);
    JS_FreeValue(qps->ctx, qps->paper);
    qps->create_canvas_fn = JS_UNDEFINED;
    qps->c2d_ctor = JS_UNDEFINED;
    qps->canvas_ctor = JS_UNDEFINED;
    qps->paper = JS_UNDEFINED;

    JS_FreeContext(qps->ctx);
    qps->ctx = NULL;
  }
  if (qps->rt != NULL) {
    JS_FreeRuntime(qps->rt);
    qps->rt = NULL;
  }
}

bool qps_register_image(qps_t *qps, const char *id, const char *path) {
  if (qps == NULL || id == NULL || path == NULL) {
    return false;
  }
  char resolved[PATH_MAX];
  const char *load_path = realpath(path, resolved);
  if (load_path == NULL) {
    load_path = path;
  }

  JSValue global = JS_GetGlobalObject(qps->ctx);
  JSValue self = JS_GetPropertyStr(qps->ctx, global, "self");
  JSValue img_ctor = JS_GetPropertyStr(qps->ctx, self, "Image");
  JSValue js_img = JS_CallConstructor(qps->ctx, img_ctor, 0, NULL);
  JS_FreeValue(qps->ctx, img_ctor);
  if (JS_IsException(js_img)) {
    JS_FreeValue(qps->ctx, self);
    JS_FreeValue(qps->ctx, global);
    return false;
  }

  qps_image_t *img = qps_js_get_image(qps->ctx, js_img);
  if (img == NULL || !qps_image_load_from_file(img, load_path)) {
    qps_log_error("Failed to load image file: %s", path);
    JS_FreeValue(qps->ctx, js_img);
    JS_FreeValue(qps->ctx, self);
    JS_FreeValue(qps->ctx, global);
    return false;
  }

  JS_SetPropertyStr(qps->ctx, js_img, "id", JS_NewString(qps->ctx, id));
  JSValue doc = JS_GetPropertyStr(qps->ctx, self, "document");
  JSValue reg_fn = JS_GetPropertyStr(qps->ctx, doc, "registerImage");
  JSValue args[2] = {JS_NewString(qps->ctx, id), js_img};
  JSValue ret = JS_Call(qps->ctx, reg_fn, doc, 2, args);
  JS_FreeValue(qps->ctx, args[0]);
  JS_FreeValue(qps->ctx, reg_fn);
  JS_FreeValue(qps->ctx, doc);
  JS_FreeValue(qps->ctx, js_img);
  JS_FreeValue(qps->ctx, self);
  JS_FreeValue(qps->ctx, global);

  bool ok = !JS_IsException(ret);
  JS_FreeValue(qps->ctx, ret);
  return ok;
}

static bool inject_paper_scope(qps_t *qps) {
  JSValue scope = JS_GetPropertyStr(qps->ctx, qps->paper, "PaperScope");
  JSValue inject_fn = JS_GetPropertyStr(qps->ctx, scope, "inject");
  JSValue input = JS_NewObject(qps->ctx);
  JS_SetPropertyStr(qps->ctx, input, "createCanvas",
                    JS_DupValue(qps->ctx, qps->create_canvas_fn));
  JSValue ret = JS_Call(qps->ctx, inject_fn, scope, 1, &input);
  JS_FreeValue(qps->ctx, input);
  JS_FreeValue(qps->ctx, inject_fn);
  JS_FreeValue(qps->ctx, scope);
  bool ok = !JS_IsException(ret);
  JS_FreeValue(qps->ctx, ret);
  return ok;
}

bool qps_create_canvas(qps_t *qps, int width, int height, JSValue *out_canvas) {
  if (!inject_paper_scope(qps)) {
    return false;
  }
  JSValue fn = JS_GetPropertyStr(qps->ctx, qps->paper, "createCanvas");
  JSValue args[3] = {
      JS_NewInt32(qps->ctx, width),
      JS_NewInt32(qps->ctx, height),
      JS_NewString(qps->ctx, "image"),
  };
  JSValue canvas = JS_Call(qps->ctx, fn, JS_UNDEFINED, 3, args);
  JS_FreeValue(qps->ctx, args[0]);
  JS_FreeValue(qps->ctx, args[1]);
  JS_FreeValue(qps->ctx, args[2]);
  JS_FreeValue(qps->ctx, fn);
  if (JS_IsException(canvas)) {
    return false;
  }
  *out_canvas = canvas;
  return true;
}

static JSValue on_draw_trampoline(JSContext *ctx, JSValueConst this_val,
                                  int argc, JSValueConst *argv) {
  (void)this_val;
  if (argc < 1) {
    return JS_UNDEFINED;
  }
  qps_canvas_t *cvs = qps_js_get_canvas(ctx, argv[0]);
  if (cvs != NULL) {
    qps_canvas_invoke_on_draw(cvs);
  }
  return JS_UNDEFINED;
}

bool qps_define_scope(qps_t *qps, const qps_scope_config_t *config,
                      JSValue *out_canvas) {
  if (qps == NULL || config == NULL || out_canvas == NULL) {
    return false;
  }
  for (size_t i = 0; i < config->image_count; i++) {
    if (!qps_register_image(qps, config->images[i].id,
                            config->images[i].path)) {
      return false;
    }
  }

  JSValue canvas = JS_UNDEFINED;
  if (!qps_create_canvas(qps, config->width, config->height, &canvas)) {
    return false;
  }

  if (config->on_draw != NULL) {
    qps_canvas_t *cvs = qps_js_get_canvas(qps->ctx, canvas);
    if (cvs != NULL) {
      qps_canvas_set_on_draw(cvs, config->on_draw, config->on_draw_user_data);
      JSValue fn =
          JS_NewCFunction(qps->ctx, on_draw_trampoline, "_onDraw", 1);
      JS_SetPropertyStr(qps->ctx, canvas, "_onDraw", fn);
    }
  }

  *out_canvas = canvas;
  return true;
}

bool qps_setup(qps_t *qps, JSValue canvas, JSValue *out_scope) {
  JSValue scope_ctor = JS_GetPropertyStr(qps->ctx, qps->paper, "PaperScope");
  JSValue instance = JS_CallConstructor(qps->ctx, scope_ctor, 0, NULL);
  JS_FreeValue(qps->ctx, scope_ctor);
  if (JS_IsException(instance)) {
    JS_FreeValue(qps->ctx, canvas);
    return false;
  }

  JSValue setup_fn = JS_GetPropertyStr(qps->ctx, instance, "setup");
  JSValue ret = JS_Call(qps->ctx, setup_fn, instance, 1, &canvas);
  JS_FreeValue(qps->ctx, setup_fn);
  JS_FreeValue(qps->ctx, canvas);
  if (JS_IsException(ret)) {
    JS_FreeValue(qps->ctx, ret);
    JS_FreeValue(qps->ctx, instance);
    return false;
  }
  JS_FreeValue(qps->ctx, ret);
  *out_scope = instance;
  return true;
}

bool qps_compile(qps_t *qps, const char *source, JSValue *out_code) {
  JSValue engine = JS_GetPropertyStr(qps->ctx, qps->paper, "PaperScript");
  JSValue compile_fn = JS_GetPropertyStr(qps->ctx, engine, "compile");
  JSValue src_val = JS_NewString(qps->ctx, source ? source : "");
  JSValue compiled = JS_Call(qps->ctx, compile_fn, engine, 1, &src_val);
  JS_FreeValue(qps->ctx, src_val);
  JS_FreeValue(qps->ctx, compile_fn);
  JS_FreeValue(qps->ctx, engine);
  if (JS_IsException(compiled)) {
    return false;
  }
  JSValue code = JS_GetPropertyStr(qps->ctx, compiled, "code");
  JS_FreeValue(qps->ctx, compiled);
  if (JS_IsException(code)) {
    return false;
  }
  *out_code = code;
  return true;
}

bool qps_execute(qps_t *qps, JSValueConst scope, JSValueConst code) {
  JSValue engine = JS_GetPropertyStr(qps->ctx, qps->paper, "PaperScript");
  JSValue exec_fn = JS_GetPropertyStr(qps->ctx, engine, "execute");
  JSValue compiled = JS_NewObject(qps->ctx);
  JS_SetPropertyStr(qps->ctx, compiled, "code", JS_DupValue(qps->ctx, code));

  JSValue args[2] = {compiled, scope};
  JSValue ret = JS_Call(qps->ctx, exec_fn, engine, 2, args);
  JS_FreeValue(qps->ctx, compiled);
  JS_FreeValue(qps->ctx, exec_fn);
  JS_FreeValue(qps->ctx, engine);
  if (JS_IsException(ret)) {
    JS_FreeValue(qps->ctx, ret);
    return false;
  }
  JS_FreeValue(qps->ctx, ret);

  JSValue project = JS_GetPropertyStr(qps->ctx, scope, "project");
  JSValue view = JS_GetPropertyStr(qps->ctx, project, "view");
  JSValue draw_fn = JS_GetPropertyStr(qps->ctx, view, "draw");
  ret = JS_Call(qps->ctx, draw_fn, view, 0, NULL);
  JS_FreeValue(qps->ctx, draw_fn);
  JS_FreeValue(qps->ctx, view);
  JS_FreeValue(qps->ctx, project);
  if (JS_IsException(ret)) {
    JS_FreeValue(qps->ctx, ret);
    return false;
  }
  JS_FreeValue(qps->ctx, ret);
  return true;
}

bool qps_export_svg(qps_t *qps, JSValueConst scope, char **out_svg) {
  JSValue project = JS_GetPropertyStr(qps->ctx, scope, "project");
  JSValue export_fn = JS_GetPropertyStr(qps->ctx, project, "exportSVG");
  JSValue options = JS_NewObject(qps->ctx);
  JS_SetPropertyStr(qps->ctx, options, "asString", JS_NewBool(qps->ctx, 1));
  JSValue ret = JS_Call(qps->ctx, export_fn, project, 1, &options);
  JS_FreeValue(qps->ctx, options);
  JS_FreeValue(qps->ctx, export_fn);
  JS_FreeValue(qps->ctx, project);
  if (JS_IsException(ret)) {
    JS_FreeValue(qps->ctx, ret);
    return false;
  }
  const char *str = JS_ToCString(qps->ctx, ret);
  if (str == NULL) {
    JS_FreeValue(qps->ctx, ret);
    return false;
  }
  *out_svg = strdup(str);
  JS_FreeCString(qps->ctx, str);
  JS_FreeValue(qps->ctx, ret);
  return *out_svg != NULL;
}
