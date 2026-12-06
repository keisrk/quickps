#include <libquickps/canvas/status.h>
#include <libquickps/logger.h>
#include <limits.h>
#include <paperjs/paper.h>
#include <stdlib.h>
#include <string.h>

#include <libquickps/quickps.hpp>

namespace qps {

namespace {

JSValue on_draw_trampoline(JSContext* ctx, JSValueConst this_val, int argc,
                           JSValueConst* argv) {
  (void)this_val;
  if (argc < 1) {
    return js_undef();
  }
  qps_canvas_t* cvs = qps_js_get_canvas(ctx, argv[0]);
  if (cvs != nullptr) {
    qps_canvas_invoke_on_draw(cvs);
  }
  return js_undef();
}

}  // namespace

QuickPs::QuickPs()
    : rt_(nullptr),
      ctx_(nullptr),
      paper_(js_undef()),
      canvas_ctor_(js_undef()),
      c2d_ctor_(js_undef()),
      create_canvas_fn_(js_undef()) {}

QuickPs::~QuickPs() { terminate(); }

void QuickPs::dump_error(FILE* out) const {
  if (ctx_ == nullptr || out == nullptr) {
    return;
  }
  JsValGuard exc(*ctx_, JS_GetException(ctx_));
  if (exc.is_null() || exc.is_undefined()) {
    return;
  }
  {
    JsStrGuard str(*ctx_, exc.get());
    if (str.ok()) {
      fprintf(out, "%s\n", str.c_str());
    }
  }
  if (JS_IsError(ctx_, exc.get())) {
    JsValGuard stack(*ctx_, JS_GetPropertyStr(ctx_, exc.get(), "stack"));
    if (!stack.is_undefined()) {
      JsStrGuard s(*ctx_, stack.get());
      if (s.ok()) {
        fprintf(out, "%s\n", s.c_str());
      }
    }
  }
}

qps_status_t QuickPs::load_paper_module() {
  size_t bc_len = 0;
  const uint8_t* bc = paper_get_bytecode(&bc_len);
  JsValGuard mod_val(*ctx_,
                     JS_ReadObject(ctx_, bc, bc_len, JS_READ_OBJ_BYTECODE));
  if (mod_val.is_exception()) {
    return QPS_JS_ERR_MODULE_LOAD;
  }

  if (JS_ResolveModule(ctx_, mod_val.get()) < 0) {
    return QPS_JS_ERR_MODULE_LOAD;
  }

  JSModuleDef* m = static_cast<JSModuleDef*>(JS_VALUE_GET_PTR(mod_val.get()));
  /* JS_EvalFunction consumes ownership of mod_val. */
  JsValGuard eval_ret(*ctx_, JS_EvalFunction(ctx_, mod_val.release()));
  if (eval_ret.is_exception()) {
    return QPS_JS_ERR_MODULE_LOAD;
  }

  JsValGuard ns(*ctx_, JS_GetModuleNamespace(ctx_, m));
  if (ns.is_exception()) {
    return QPS_JS_ERR_MODULE_LOAD;
  }

  JsValGuard paper(*ctx_, JS_GetPropertyStr(ctx_, ns.get(), "default"));
  if (paper.is_exception()) {
    return QPS_JS_ERR_MODULE_LOAD;
  }

  paper_ = paper.release();
  return QPS_OK;
}

qps_status_t QuickPs::init() {
  terminate();

  rt_ = JS_NewRuntime();
  if (rt_ == nullptr) {
    return QPS_ERR_OOM;
  }
#if defined(__SANITIZE_ADDRESS__)
  JS_SetMaxStackSize(rt_, 0);
#elif defined(__has_feature)
#if __has_feature(address_sanitizer)
  JS_SetMaxStackSize(rt_, 0);
#else
  JS_SetMaxStackSize(rt_, 2u * 1024u * 1024u);
#endif
#else
  JS_SetMaxStackSize(rt_, 2u * 1024u * 1024u);
#endif
  ctx_ = JS_NewContext(rt_);
  if (ctx_ == nullptr) {
    JS_FreeRuntime(rt_);
    rt_ = nullptr;
    return QPS_ERR_OOM;
  }

  qps_register_canvas_module(ctx_);

  qps_status_t err = load_paper_module();
  if (err != QPS_OK) {
    terminate();
    return err;
  }

  canvas_ctor_ = qps_register_canvas_class(ctx_);
  create_canvas_fn_ = qps_new_create_canvas_fn(ctx_);
  c2d_ctor_ = qps_register_context2d_class(ctx_);

  /* Ensure window.HTMLCanvasElement points to our canvas constructor. */
  JsValGuard global(*ctx_, JS_GetGlobalObject(ctx_));
  JsValGuard self(*ctx_, JS_GetPropertyStr(ctx_, global.get(), "self"));
  JsValGuard window(*ctx_, JS_GetPropertyStr(ctx_, self.get(), "window"));
  if (window.is_object()) {
    JS_SetPropertyStr(ctx_, window.get(), "HTMLCanvasElement",
                      JS_DupValue(ctx_, canvas_ctor_));
  }

  return QPS_OK;
}

void QuickPs::terminate() {
  if (ctx_ != nullptr) {
    JS_FreeValue(ctx_, create_canvas_fn_);
    JS_FreeValue(ctx_, c2d_ctor_);
    JS_FreeValue(ctx_, canvas_ctor_);
    JS_FreeValue(ctx_, paper_);
    create_canvas_fn_ = js_undef();
    c2d_ctor_ = js_undef();
    canvas_ctor_ = js_undef();
    paper_ = js_undef();

    JS_FreeContext(ctx_);
    ctx_ = nullptr;
  }
  if (rt_ != nullptr) {
    JS_FreeRuntime(rt_);
    rt_ = nullptr;
  }
}

qps_status_t QuickPs::register_image(const char* id, const char* path) {
  if (ctx_ == nullptr || id == nullptr || path == nullptr) {
    return QPS_ERR_INVALID_ARG;
  }
  char resolved[PATH_MAX];
  const char* load_path = realpath(path, resolved);
  if (load_path == nullptr) {
    load_path = path;
  }

  JsValGuard global(*ctx_, JS_GetGlobalObject(ctx_));
  JsValGuard self(*ctx_, JS_GetPropertyStr(ctx_, global.get(), "self"));
  JsValGuard img_ctor(*ctx_, JS_GetPropertyStr(ctx_, self.get(), "Image"));
  JsValGuard js_img(*ctx_,
                    JS_CallConstructor(ctx_, img_ctor.get(), 0, nullptr));
  if (js_img.is_exception()) {
    return QPS_JS_ERR_EXCEPTION;
  }

  qps_image_t* img = qps_js_get_image(ctx_, js_img.get());
  if (img == nullptr || !qps_image_load_from_file(img, load_path)) {
    qps_log_error("[%s] Failed to load image file: %s",
                  qps_status_name(QPS_CANVAS_ERR_IMAGE_LOAD), path);
    return QPS_CANVAS_ERR_IMAGE_LOAD;
  }

  JS_SetPropertyStr(ctx_, js_img.get(), "id", JS_NewString(ctx_, id));
  JsValGuard doc(*ctx_, JS_GetPropertyStr(ctx_, self.get(), "document"));
  JsValGuard reg_fn(*ctx_,
                    JS_GetPropertyStr(ctx_, doc.get(), "registerImage"));
  JsValGuard id_val(*ctx_, JS_NewString(ctx_, id));
  JSValue args[2] = {id_val.get(), js_img.get()};
  JsValGuard ret(*ctx_, JS_Call(ctx_, reg_fn.get(), doc.get(), 2, args));
  return ret.is_exception() ? QPS_JS_ERR_EXCEPTION : QPS_OK;
}

qps_status_t QuickPs::inject_paper_scope() {
  JsValGuard scope(*ctx_, JS_GetPropertyStr(ctx_, paper_, "PaperScope"));
  JsValGuard inject_fn(*ctx_, JS_GetPropertyStr(ctx_, scope.get(), "inject"));
  JsValGuard input(*ctx_, JS_NewObject(ctx_));
  JS_SetPropertyStr(ctx_, input.get(), "createCanvas",
                    JS_DupValue(ctx_, create_canvas_fn_));
  JSValue input_val = input.get();
  JsValGuard ret(*ctx_,
                 JS_Call(ctx_, inject_fn.get(), scope.get(), 1, &input_val));
  return ret.is_exception() ? QPS_JS_ERR_EXCEPTION : QPS_OK;
}

qps_status_t QuickPs::create_canvas(int width, int height,
                                    JsValGuard& out_canvas) {
  out_canvas.reset(js_undef());
  if (ctx_ == nullptr) {
    return QPS_ERR_INVALID_ARG;
  }
  qps_status_t err = inject_paper_scope();
  if (err != QPS_OK) {
    return err;
  }
  JsValGuard fn(*ctx_, JS_GetPropertyStr(ctx_, paper_, "createCanvas"));
  JsValGuard w_val(*ctx_, JS_NewInt32(ctx_, width));
  JsValGuard h_val(*ctx_, JS_NewInt32(ctx_, height));
  JsValGuard type_val(*ctx_, JS_NewString(ctx_, "image"));
  JSValue args[3] = {w_val.get(), h_val.get(), type_val.get()};
  JsValGuard canvas(*ctx_, JS_Call(ctx_, fn.get(), js_undef(), 3, args));
  if (canvas.is_exception()) {
    return QPS_JS_ERR_EXCEPTION;
  }
  out_canvas.reset(canvas.release());
  return QPS_OK;
}

qps_status_t QuickPs::define_scope(const ScopeConfig& config,
                                   JsValGuard& out_canvas) {
  out_canvas.reset(js_undef());
  if (ctx_ == nullptr) {
    return QPS_ERR_INVALID_ARG;
  }
  for (size_t i = 0; i < config.image_count; i++) {
    qps_status_t err =
        register_image(config.images[i].id, config.images[i].path);
    if (err != QPS_OK) {
      return err;
    }
  }

  JsValGuard canvas(*ctx_);
  qps_status_t err = create_canvas(config.width, config.height, canvas);
  if (err != QPS_OK) {
    return err;
  }

  if (config.on_draw != nullptr) {
    qps_canvas_t* cvs = qps_js_get_canvas(ctx_, canvas.get());
    if (cvs != nullptr) {
      qps_canvas_set_on_draw(cvs, config.on_draw, config.on_draw_user_data);
      JSValue fn = JS_NewCFunction(ctx_, on_draw_trampoline, "_onDraw", 1);
      JS_SetPropertyStr(ctx_, canvas.get(), "_onDraw", fn);
    }
  }

  out_canvas.reset(canvas.release());
  return QPS_OK;
}

qps_status_t QuickPs::setup(JsValGuard& canvas, JsValGuard& out_scope) {
  out_scope.reset(js_undef());
  if (ctx_ == nullptr) {
    return QPS_ERR_INVALID_ARG;
  }
  JsValGuard scope_ctor(*ctx_, JS_GetPropertyStr(ctx_, paper_, "PaperScope"));
  JsValGuard instance(*ctx_,
                      JS_CallConstructor(ctx_, scope_ctor.get(), 0, nullptr));
  if (instance.is_exception()) {
    return QPS_JS_ERR_EXCEPTION;
  }

  JsValGuard setup_fn(*ctx_, JS_GetPropertyStr(ctx_, instance.get(), "setup"));
  JSValue canvas_arg = canvas.get();
  JsValGuard ret(*ctx_,
                 JS_Call(ctx_, setup_fn.get(), instance.get(), 1, &canvas_arg));
  if (ret.is_exception()) {
    return QPS_JS_ERR_EXCEPTION;
  }
  out_scope.reset(instance.release());
  return QPS_OK;
}

qps_status_t QuickPs::compile(const char* source, JsValGuard& out_code) {
  out_code.reset(js_undef());
  if (ctx_ == nullptr) {
    return QPS_ERR_INVALID_ARG;
  }
  JsValGuard engine(*ctx_, JS_GetPropertyStr(ctx_, paper_, "PaperScript"));
  JsValGuard compile_fn(*ctx_,
                        JS_GetPropertyStr(ctx_, engine.get(), "compile"));
  JsValGuard src_val(*ctx_, JS_NewString(ctx_, source ? source : ""));
  JSValue src_arg = src_val.get();
  JsValGuard compiled(
      *ctx_, JS_Call(ctx_, compile_fn.get(), engine.get(), 1, &src_arg));
  if (compiled.is_exception()) {
    return QPS_JS_ERR_COMPILE;
  }
  JsValGuard code(*ctx_, JS_GetPropertyStr(ctx_, compiled.get(), "code"));
  if (code.is_exception()) {
    return QPS_JS_ERR_COMPILE;
  }
  out_code.reset(code.release());
  return QPS_OK;
}

qps_status_t QuickPs::execute(const JsValGuard& scope, const JsValGuard& code) {
  if (ctx_ == nullptr) {
    return QPS_ERR_INVALID_ARG;
  }
  {
    JsValGuard engine(*ctx_, JS_GetPropertyStr(ctx_, paper_, "PaperScript"));
    JsValGuard exec_fn(*ctx_, JS_GetPropertyStr(ctx_, engine.get(), "execute"));
    JsValGuard compiled(*ctx_, JS_NewObject(ctx_));
    JS_SetPropertyStr(ctx_, compiled.get(), "code",
                      JS_DupValue(ctx_, code.get()));

    JSValue args[2] = {compiled.get(), scope.get()};
    JsValGuard ret(*ctx_,
                   JS_Call(ctx_, exec_fn.get(), engine.get(), 2, args));
    if (ret.is_exception()) {
      return QPS_JS_ERR_EXECUTE;
    }
  }

  JsValGuard project(*ctx_, JS_GetPropertyStr(ctx_, scope.get(), "project"));
  JsValGuard view(*ctx_, JS_GetPropertyStr(ctx_, project.get(), "view"));
  JsValGuard draw_fn(*ctx_, JS_GetPropertyStr(ctx_, view.get(), "draw"));
  JsValGuard ret(*ctx_, JS_Call(ctx_, draw_fn.get(), view.get(), 0, nullptr));
  return ret.is_exception() ? QPS_JS_ERR_EXECUTE : QPS_OK;
}

qps_status_t QuickPs::export_svg(const JsValGuard& scope,
                                 OwnedBuf<char>& out_svg) {
  out_svg.reset();
  if (ctx_ == nullptr) {
    return QPS_ERR_INVALID_ARG;
  }
  JsValGuard project(*ctx_, JS_GetPropertyStr(ctx_, scope.get(), "project"));
  JsValGuard export_fn(*ctx_,
                       JS_GetPropertyStr(ctx_, project.get(), "exportSVG"));
  JsValGuard options(*ctx_, JS_NewObject(ctx_));
  JS_SetPropertyStr(ctx_, options.get(), "asString", JS_NewBool(ctx_, 1));
  JSValue opt_arg = options.get();
  JsValGuard ret(*ctx_,
                 JS_Call(ctx_, export_fn.get(), project.get(), 1, &opt_arg));
  if (ret.is_exception()) {
    return QPS_JS_ERR_EXCEPTION;
  }
  JsStrGuard str(*ctx_, ret.get());
  if (!str.ok()) {
    return QPS_ERR_OOM;
  }
  OwnedBuf<char> tmp(strdup(str.c_str()));
  if (!tmp.ok()) {
    return QPS_ERR_OOM;
  }
  out_svg.swap(tmp);
  return QPS_OK;
}

}  // namespace qps
