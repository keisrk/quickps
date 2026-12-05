#include <libquickps/canvas/facade.h>
#include <paperjs/paper.h>
#include <quickjs.h>
#include <stdio.h>

#if defined(__GNUC__) || defined(__clang__)
#define QPS_EXPORT __attribute__((visibility("default")))
#else
#define QPS_EXPORT
#endif

QPS_EXPORT JSModuleDef *js_init_module_qps(JSContext *ctx,
                                           const char *module_name);

QPS_EXPORT JSModuleDef *js_init_module(JSContext *ctx,
                                       const char *module_name) {
  return js_init_module_qps(ctx, module_name);
}

QPS_EXPORT JSModuleDef *js_init_module_qps(JSContext *ctx,
                                           const char *module_name) {
  qps_register_canvas_module(ctx);

  size_t src_len = 0;
  const char *src = paper_get_source(&src_len);
  JSValue mod_val = JS_Eval(ctx, src, src_len, module_name,
                            JS_EVAL_TYPE_MODULE | JS_EVAL_FLAG_COMPILE_ONLY);
  if (JS_IsException(mod_val)) {
    JSValue exc = JS_GetException(ctx);
    const char *str = JS_ToCString(ctx, exc);
    fprintf(stderr, "JS_Eval exception: %s\n", str ? str : "unknown");
    JS_FreeCString(ctx, str);
    JS_FreeValue(ctx, exc);
    return NULL;
  }

  JSModuleDef *m = (JSModuleDef *)JS_VALUE_GET_PTR(mod_val);
  JS_FreeValue(ctx, mod_val);
  return m;
}
