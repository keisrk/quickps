#include <libquickps/canvas/status.h>
#include <libquickps/logger.h>
#include <libquickps/quickps.h>
#include <limits.h>
#include <paperjs/paper.h>
#include <stdlib.h>
#include <string.h>

#include <libquickps/qjs.hpp>

extern "C" {

void qps_dump_error(JSContext* ctx, FILE* out) {
  if (ctx == nullptr || out == nullptr) {
    return;
  }
  qps::JsValGuard exc(*ctx, JS_GetException(ctx));
  if (exc.is_null() || exc.is_undefined()) {
    return;
  }
  {
    qps::JsStrGuard str(*ctx, exc.get());
    if (str.ok()) {
      fprintf(out, "%s\n", str.c_str());
    }
  }
  if (JS_IsError(ctx, exc.get())) {
    qps::JsValGuard stack(*ctx, JS_GetPropertyStr(ctx, exc.get(), "stack"));
    if (!stack.is_undefined()) {
      qps::JsStrGuard s(*ctx, stack.get());
      if (s.ok()) {
        fprintf(out, "%s\n", s.c_str());
      }
    }
  }
}

static qps_status_t load_paper_module(qps_t* qps) {
  size_t bc_len = 0;
  const uint8_t* bc = paper_get_bytecode(&bc_len);
  qps::JsValGuard mod_val(
      *qps->ctx, JS_ReadObject(qps->ctx, bc, bc_len, JS_READ_OBJ_BYTECODE));
  if (mod_val.is_exception()) {
    return QPS_JS_ERR_MODULE_LOAD;
  }

  if (JS_ResolveModule(qps->ctx, mod_val.get()) < 0) {
    return QPS_JS_ERR_MODULE_LOAD;
  }

  JSModuleDef* m = static_cast<JSModuleDef*>(JS_VALUE_GET_PTR(mod_val.get()));
  /* JS_EvalFunction consumes ownership of mod_val. */
  qps::JsValGuard eval_ret(*qps->ctx,
                           JS_EvalFunction(qps->ctx, mod_val.release()));
  if (eval_ret.is_exception()) {
    return QPS_JS_ERR_MODULE_LOAD;
  }

  qps::JsValGuard ns(*qps->ctx, JS_GetModuleNamespace(qps->ctx, m));
  if (ns.is_exception()) {
    return QPS_JS_ERR_MODULE_LOAD;
  }

  qps::JsValGuard paper(*qps->ctx,
                        JS_GetPropertyStr(qps->ctx, ns.get(), "default"));
  if (paper.is_exception()) {
    return QPS_JS_ERR_MODULE_LOAD;
  }

  qps->paper = paper.release();
  return QPS_OK;
}

qps_status_t qps_init(qps_t* qps) {
  if (qps == nullptr) {
    return QPS_ERR_INVALID_ARG;
  }
  memset(qps, 0, sizeof(*qps));
  qps->paper = qps::js_undef();
  qps->canvas_ctor = qps::js_undef();
  qps->c2d_ctor = qps::js_undef();
  qps->create_canvas_fn = qps::js_undef();

  qps->rt = JS_NewRuntime();
  if (qps->rt == nullptr) {
    return QPS_ERR_OOM;
  }
#if defined(__SANITIZE_ADDRESS__)
  JS_SetMaxStackSize(qps->rt, 0);
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
  JS_SetMaxStackSize(qps->rt, 0);
#else
  JS_SetMaxStackSize(qps->rt, 2u * 1024u * 1024u);
#endif
#else
  JS_SetMaxStackSize(qps->rt, 2u * 1024u * 1024u);
#endif
  qps->ctx = JS_NewContext(qps->rt);
  if (qps->ctx == nullptr) {
    JS_FreeRuntime(qps->rt);
    qps->rt = nullptr;
    return QPS_ERR_OOM;
  }

  qps_register_canvas_module(qps->ctx);

  qps_status_t err = load_paper_module(qps);
  if (err != QPS_OK) {
    qps_terminate(qps);
    return err;
  }

  qps->canvas_ctor = qps_register_canvas_class(qps->ctx);
  qps->create_canvas_fn = qps_new_create_canvas_fn(qps->ctx);
  qps->c2d_ctor = qps_register_context2d_class(qps->ctx);

  /* Ensure window.HTMLCanvasElement points to our canvas constructor. */
  qps::JsValGuard global(*qps->ctx, JS_GetGlobalObject(qps->ctx));
  qps::JsValGuard self(*qps->ctx,
                       JS_GetPropertyStr(qps->ctx, global.get(), "self"));
  qps::JsValGuard window(*qps->ctx,
                         JS_GetPropertyStr(qps->ctx, self.get(), "window"));
  if (window.is_object()) {
    JS_SetPropertyStr(qps->ctx, window.get(), "HTMLCanvasElement",
                      JS_DupValue(qps->ctx, qps->canvas_ctor));
  }

  return QPS_OK;
}

void qps_terminate(qps_t* qps) {
  if (qps == nullptr) {
    return;
  }
  if (qps->ctx != nullptr) {
    JS_FreeValue(qps->ctx, qps->create_canvas_fn);
    JS_FreeValue(qps->ctx, qps->c2d_ctor);
    JS_FreeValue(qps->ctx, qps->canvas_ctor);
    JS_FreeValue(qps->ctx, qps->paper);
    qps->create_canvas_fn = qps::js_undef();
    qps->c2d_ctor = qps::js_undef();
    qps->canvas_ctor = qps::js_undef();
    qps->paper = qps::js_undef();

    JS_FreeContext(qps->ctx);
    qps->ctx = nullptr;
  }
  if (qps->rt != nullptr) {
    JS_FreeRuntime(qps->rt);
    qps->rt = nullptr;
  }
}

qps_status_t qps_register_image(qps_t* qps, const char* id, const char* path) {
  if (qps == nullptr || id == nullptr || path == nullptr) {
    return QPS_ERR_INVALID_ARG;
  }
  char resolved[PATH_MAX];
  const char* load_path = realpath(path, resolved);
  if (load_path == nullptr) {
    load_path = path;
  }

  qps::JsValGuard global(*qps->ctx, JS_GetGlobalObject(qps->ctx));
  qps::JsValGuard self(*qps->ctx,
                       JS_GetPropertyStr(qps->ctx, global.get(), "self"));
  qps::JsValGuard img_ctor(*qps->ctx,
                           JS_GetPropertyStr(qps->ctx, self.get(), "Image"));
  qps::JsValGuard js_img(
      *qps->ctx, JS_CallConstructor(qps->ctx, img_ctor.get(), 0, nullptr));
  if (js_img.is_exception()) {
    return QPS_JS_ERR_EXCEPTION;
  }

  qps_image_t* img = qps_js_get_image(qps->ctx, js_img.get());
  if (img == nullptr || !qps_image_load_from_file(img, load_path)) {
    qps_log_error("[%s] Failed to load image file: %s",
                  qps_status_name(QPS_CANVAS_ERR_IMAGE_LOAD), path);
    return QPS_CANVAS_ERR_IMAGE_LOAD;
  }

  JS_SetPropertyStr(qps->ctx, js_img.get(), "id", JS_NewString(qps->ctx, id));
  qps::JsValGuard doc(*qps->ctx,
                      JS_GetPropertyStr(qps->ctx, self.get(), "document"));
  qps::JsValGuard reg_fn(
      *qps->ctx, JS_GetPropertyStr(qps->ctx, doc.get(), "registerImage"));
  qps::JsValGuard id_val(*qps->ctx, JS_NewString(qps->ctx, id));
  JSValue args[2] = {id_val.get(), js_img.get()};
  qps::JsValGuard ret(*qps->ctx,
                      JS_Call(qps->ctx, reg_fn.get(), doc.get(), 2, args));
  return ret.is_exception() ? QPS_JS_ERR_EXCEPTION : QPS_OK;
}

static qps_status_t inject_paper_scope(qps_t* qps) {
  qps::JsValGuard scope(*qps->ctx,
                        JS_GetPropertyStr(qps->ctx, qps->paper, "PaperScope"));
  qps::JsValGuard inject_fn(*qps->ctx,
                            JS_GetPropertyStr(qps->ctx, scope.get(), "inject"));
  qps::JsValGuard input(*qps->ctx, JS_NewObject(qps->ctx));
  JS_SetPropertyStr(qps->ctx, input.get(), "createCanvas",
                    JS_DupValue(qps->ctx, qps->create_canvas_fn));
  JSValue input_val = input.get();
  qps::JsValGuard ret(
      *qps->ctx, JS_Call(qps->ctx, inject_fn.get(), scope.get(), 1, &input_val));
  return ret.is_exception() ? QPS_JS_ERR_EXCEPTION : QPS_OK;
}

qps_status_t qps_create_canvas(qps_t* qps, int width, int height,
                               JSValue* out_canvas) {
  if (qps == nullptr || out_canvas == nullptr) {
    return QPS_ERR_INVALID_ARG;
  }
  qps_status_t err = inject_paper_scope(qps);
  if (err != QPS_OK) {
    return err;
  }
  qps::JsValGuard fn(*qps->ctx,
                     JS_GetPropertyStr(qps->ctx, qps->paper, "createCanvas"));
  qps::JsValGuard w_val(*qps->ctx, JS_NewInt32(qps->ctx, width));
  qps::JsValGuard h_val(*qps->ctx, JS_NewInt32(qps->ctx, height));
  qps::JsValGuard type_val(*qps->ctx, JS_NewString(qps->ctx, "image"));
  JSValue args[3] = {w_val.get(), h_val.get(), type_val.get()};
  qps::JsValGuard canvas(*qps->ctx,
                         JS_Call(qps->ctx, fn.get(), qps::js_undef(), 3, args));
  if (canvas.is_exception()) {
    return QPS_JS_ERR_EXCEPTION;
  }
  *out_canvas = canvas.release();
  return QPS_OK;
}

static JSValue on_draw_trampoline(JSContext* ctx, JSValueConst this_val,
                                  int argc, JSValueConst* argv) {
  (void)this_val;
  if (argc < 1) {
    return qps::js_undef();
  }
  qps_canvas_t* cvs = qps_js_get_canvas(ctx, argv[0]);
  if (cvs != nullptr) {
    qps_canvas_invoke_on_draw(cvs);
  }
  return qps::js_undef();
}

qps_status_t qps_define_scope(qps_t* qps, const qps_scope_config_t* config,
                              JSValue* out_canvas) {
  if (qps == nullptr || config == nullptr || out_canvas == nullptr) {
    return QPS_ERR_INVALID_ARG;
  }
  for (size_t i = 0; i < config->image_count; i++) {
    qps_status_t err =
        qps_register_image(qps, config->images[i].id, config->images[i].path);
    if (err != QPS_OK) {
      return err;
    }
  }

  qps::JsValGuard canvas(*qps->ctx);
  qps_status_t err =
      qps_create_canvas(qps, config->width, config->height, canvas.slot());
  if (err != QPS_OK) {
    return err;
  }

  if (config->on_draw != nullptr) {
    qps_canvas_t* cvs = qps_js_get_canvas(qps->ctx, canvas.get());
    if (cvs != nullptr) {
      qps_canvas_set_on_draw(cvs, config->on_draw, config->on_draw_user_data);
      JSValue fn = JS_NewCFunction(qps->ctx, on_draw_trampoline, "_onDraw", 1);
      JS_SetPropertyStr(qps->ctx, canvas.get(), "_onDraw", fn);
    }
  }

  *out_canvas = canvas.release();
  return QPS_OK;
}

qps_status_t qps_setup(qps_t* qps, JSValue canvas, JSValue* out_scope) {
  if (qps == nullptr || out_scope == nullptr) {
    return QPS_ERR_INVALID_ARG;
  }
  qps::JsValGuard canvas_guard(*qps->ctx, canvas);
  qps::JsValGuard scope_ctor(
      *qps->ctx, JS_GetPropertyStr(qps->ctx, qps->paper, "PaperScope"));
  qps::JsValGuard instance(
      *qps->ctx, JS_CallConstructor(qps->ctx, scope_ctor.get(), 0, nullptr));
  if (instance.is_exception()) {
    return QPS_JS_ERR_EXCEPTION;
  }

  qps::JsValGuard setup_fn(
      *qps->ctx, JS_GetPropertyStr(qps->ctx, instance.get(), "setup"));
  JSValue canvas_arg = canvas_guard.get();
  qps::JsValGuard ret(*qps->ctx, JS_Call(qps->ctx, setup_fn.get(),
                                         instance.get(), 1, &canvas_arg));
  if (ret.is_exception()) {
    return QPS_JS_ERR_EXCEPTION;
  }
  *out_scope = instance.release();
  return QPS_OK;
}

qps_status_t qps_compile(qps_t* qps, const char* source, JSValue* out_code) {
  if (qps == nullptr || out_code == nullptr) {
    return QPS_ERR_INVALID_ARG;
  }
  qps::JsValGuard engine(
      *qps->ctx, JS_GetPropertyStr(qps->ctx, qps->paper, "PaperScript"));
  qps::JsValGuard compile_fn(
      *qps->ctx, JS_GetPropertyStr(qps->ctx, engine.get(), "compile"));
  qps::JsValGuard src_val(*qps->ctx,
                          JS_NewString(qps->ctx, source ? source : ""));
  JSValue src_arg = src_val.get();
  qps::JsValGuard compiled(
      *qps->ctx, JS_Call(qps->ctx, compile_fn.get(), engine.get(), 1, &src_arg));
  if (compiled.is_exception()) {
    return QPS_JS_ERR_COMPILE;
  }
  qps::JsValGuard code(*qps->ctx,
                       JS_GetPropertyStr(qps->ctx, compiled.get(), "code"));
  if (code.is_exception()) {
    return QPS_JS_ERR_COMPILE;
  }
  *out_code = code.release();
  return QPS_OK;
}

qps_status_t qps_execute(qps_t* qps, JSValueConst scope, JSValueConst code) {
  if (qps == nullptr) {
    return QPS_ERR_INVALID_ARG;
  }
  {
    qps::JsValGuard engine(
        *qps->ctx, JS_GetPropertyStr(qps->ctx, qps->paper, "PaperScript"));
    qps::JsValGuard exec_fn(
        *qps->ctx, JS_GetPropertyStr(qps->ctx, engine.get(), "execute"));
    qps::JsValGuard compiled(*qps->ctx, JS_NewObject(qps->ctx));
    JS_SetPropertyStr(qps->ctx, compiled.get(), "code",
                      JS_DupValue(qps->ctx, code));

    JSValue args[2] = {compiled.get(), scope};
    qps::JsValGuard ret(
        *qps->ctx, JS_Call(qps->ctx, exec_fn.get(), engine.get(), 2, args));
    if (ret.is_exception()) {
      return QPS_JS_ERR_EXECUTE;
    }
  }

  qps::JsValGuard project(*qps->ctx,
                          JS_GetPropertyStr(qps->ctx, scope, "project"));
  qps::JsValGuard view(*qps->ctx,
                       JS_GetPropertyStr(qps->ctx, project.get(), "view"));
  qps::JsValGuard draw_fn(*qps->ctx,
                          JS_GetPropertyStr(qps->ctx, view.get(), "draw"));
  qps::JsValGuard ret(*qps->ctx,
                      JS_Call(qps->ctx, draw_fn.get(), view.get(), 0, nullptr));
  return ret.is_exception() ? QPS_JS_ERR_EXECUTE : QPS_OK;
}

qps_status_t qps_export_svg(qps_t* qps, JSValueConst scope, char** out_svg) {
  if (qps == nullptr || out_svg == nullptr) {
    return QPS_ERR_INVALID_ARG;
  }
  qps::JsValGuard project(*qps->ctx,
                          JS_GetPropertyStr(qps->ctx, scope, "project"));
  qps::JsValGuard export_fn(
      *qps->ctx, JS_GetPropertyStr(qps->ctx, project.get(), "exportSVG"));
  qps::JsValGuard options(*qps->ctx, JS_NewObject(qps->ctx));
  JS_SetPropertyStr(qps->ctx, options.get(), "asString",
                    JS_NewBool(qps->ctx, 1));
  JSValue opt_arg = options.get();
  qps::JsValGuard ret(
      *qps->ctx, JS_Call(qps->ctx, export_fn.get(), project.get(), 1, &opt_arg));
  if (ret.is_exception()) {
    return QPS_JS_ERR_EXCEPTION;
  }
  qps::JsStrGuard str(*qps->ctx, ret.get());
  if (!str.ok()) {
    return QPS_ERR_OOM;
  }
  *out_svg = strdup(str.c_str());
  return *out_svg != nullptr ? QPS_OK : QPS_ERR_OOM;
}

}  // extern "C"
