#include <quickjs.h>
#include <stdio.h>

#include "libquickps/canvas/facade.h"
#include "libquickps/qjs.h"
#include "paperjs/paper.h"

#if defined(__GNUC__) || defined(__clang__)
#define QPS_EXPORT __attribute__((visibility("default")))
#else
#define QPS_EXPORT
#endif

extern "C" {

QPS_EXPORT JSModuleDef* js_init_module_qps(JSContext* ctx,
                                           const char* module_name);

QPS_EXPORT JSModuleDef* js_init_module(JSContext* ctx,
                                       const char* module_name) {
  return js_init_module_qps(ctx, module_name);
}

QPS_EXPORT JSModuleDef* js_init_module_qps(JSContext* ctx,
                                           const char* module_name) {
  qps_register_canvas_module(ctx);

  size_t src_len = 0;
  const char* src = qps::GetPaperSource(&src_len);
  qps::JsValGuard mod_val(
      *ctx, JS_Eval(ctx, src, src_len, module_name,
                    JS_EVAL_TYPE_MODULE | JS_EVAL_FLAG_COMPILE_ONLY));
  if (mod_val.is_exception()) {
    qps::JsValGuard exc(*ctx, JS_GetException(ctx));
    qps::JsStrGuard str(*ctx, exc.get());
    fprintf(stderr, "JS_Eval exception: %s\n",
            str.ok() ? str.c_str() : "unknown");
    return nullptr;
  }

  return static_cast<JSModuleDef*>(JS_VALUE_GET_PTR(mod_val.get()));
}

}  // extern "C"
