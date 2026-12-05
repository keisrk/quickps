#include <assert.h>
#include <libquickps/canvas/facade.c>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

#ifdef __CPROVER__
extern int nondet_int(void);
extern int32_t nondet_int32(void);
extern uint32_t nondet_uint32(void);
extern double nondet_double(void);
extern bool nondet_bool(void);
#else
static int nondet_int(void) { return 0; }
static int32_t nondet_int32(void) { return 4; }
static uint32_t nondet_uint32(void) { return 2; }
static double nondet_double(void) { return 1.0; }
static bool nondet_bool(void) { return true; }
#endif

/* --- Minimal QuickJS & Blend2D/canvas black-box stubs --- */

static uint8_t g_dummy_c2d;
static uint8_t g_dummy_cvs;

void *JS_GetOpaque2(JSContext *ctx, JSValueConst obj, JSClassID class_id) {
  (void)ctx;
  (void)obj;
  if (nondet_bool()) {
    return NULL;
  }
  if (class_id == g_context2d_class_id) {
    return &g_dummy_c2d;
  }
  if (class_id == g_canvas_class_id) {
    return &g_dummy_cvs;
  }
  return NULL;
}

int JS_ToInt32(JSContext *ctx, int32_t *pres, JSValueConst val) {
  (void)ctx;
  (void)val;
  if (nondet_bool()) {
    return -1;
  }
  *pres = nondet_int32();
  return 0;
}

int JS_ToUint32(JSContext *ctx, uint32_t *pres, JSValueConst val) {
  (void)ctx;
  (void)val;
  if (nondet_bool()) {
    return -1;
  }
  uint32_t v = nondet_uint32();
#ifdef __CPROVER__
  __CPROVER_assume(v <= 4u);
#else
  if (v > 4u) v = 4u;
#endif
  *pres = v;
  return 0;
}

int JS_ToFloat64(JSContext *ctx, double *pres, JSValueConst val) {
  (void)ctx;
  (void)val;
  if (nondet_bool()) {
    return -1;
  }
  *pres = nondet_double();
  return 0;
}

const char *JS_ToCStringLen2(JSContext *ctx, size_t *plen, JSValueConst val,
                             int cesu8) {
  (void)ctx;
  (void)val;
  (void)cesu8;
  char *s = (char *)malloc(4u);
  if (!s) {
    if (plen) *plen = 0;
    return NULL;
  }
  s[0] = 'a';
  s[1] = '\0';
  if (plen) *plen = 1u;
  return s;
}

void JS_FreeCString(JSContext *ctx, const char *ptr) {
  (void)ctx;
  free((void *)ptr);
}

void __JS_FreeValue(JSContext *ctx, JSValue v) {
  (void)ctx;
  (void)v;
}

int JS_IsArray(JSContext *ctx, JSValueConst val) {
  (void)ctx;
  (void)val;
  return nondet_bool() ? 1 : 0;
}

JSValue JS_GetPropertyStr(JSContext *ctx, JSValueConst this_obj,
                          const char *prop) {
  (void)ctx;
  (void)this_obj;
  (void)prop;
  return JS_UNDEFINED;
}

JSValue JS_GetPropertyUint32(JSContext *ctx, JSValueConst this_obj,
                             uint32_t idx) {
  (void)ctx;
  (void)this_obj;
  (void)idx;
  return JS_UNDEFINED;
}

int JS_SetPropertyStr(JSContext *ctx, JSValueConst this_obj, const char *prop,
                      JSValue val) {
  (void)ctx;
  (void)this_obj;
  (void)prop;
  (void)val;
  return 1;
}

int JS_SetPropertyUint32(JSContext *ctx, JSValueConst this_obj, uint32_t idx,
                         JSValue val) {
  (void)ctx;
  (void)this_obj;
  (void)idx;
  (void)val;
  return 1;
}

JSValue JS_NewObject(JSContext *ctx) {
  (void)ctx;
  return JS_UNDEFINED;
}

JSValue JS_NewArray(JSContext *ctx) {
  (void)ctx;
  return JS_UNDEFINED;
}

JSValue JS_NewTypedArray(JSContext *ctx, int argc, JSValueConst *argv,
                         JSTypedArrayEnum array_type) {
  (void)ctx;
  (void)argc;
  (void)argv;
  (void)array_type;
  return nondet_bool() ? JS_EXCEPTION : JS_UNDEFINED;
}

JSValue JS_NewStringLen(JSContext *ctx, const char *str1, size_t len1) {
  (void)ctx;
  (void)str1;
  (void)len1;
  return JS_UNDEFINED;
}

JSValue JS_ThrowTypeError(JSContext *ctx, const char *fmt, ...) {
  (void)ctx;
  (void)fmt;
  return JS_EXCEPTION;
}

JSValue JS_ThrowRangeError(JSContext *ctx, const char *fmt, ...) {
  (void)ctx;
  (void)fmt;
  return JS_EXCEPTION;
}

JSValue JS_ThrowInternalError(JSContext *ctx, const char *fmt, ...) {
  (void)ctx;
  (void)fmt;
  return JS_EXCEPTION;
}

JSValue JS_ThrowOutOfMemory(JSContext *ctx) {
  (void)ctx;
  return JS_EXCEPTION;
}

/* --- Black-box stubs for qps_context_* / qps_canvas_* --- */

void qps_context_set_line_dash(qps_context_t *ctx, const double *segments,
                               size_t count) {
  (void)ctx;
  (void)segments;
  (void)count;
}

double *qps_context_get_line_dash(const qps_context_t *ctx, size_t *out_count) {
  (void)ctx;
  uint32_t n = nondet_uint32();
#ifdef __CPROVER__
  __CPROVER_assume(n <= 4u);
#else
  if (n > 4u) n = 4u;
#endif
  if (n == 0) {
    *out_count = 0;
    return NULL;
  }
  double *out = (double *)malloc(n * sizeof(double));
  if (!out) {
    *out_count = 0;
    return NULL;
  }
  for (uint32_t i = 0; i < n; i++) {
    out[i] = 1.0;
  }
  *out_count = n;
  return out;
}

char *qps_canvas_to_data_url(const qps_canvas_t *cvs, const char *type) {
  (void)cvs;
  (void)type;
  char *url = (char *)malloc(8u);
  if (!url) return NULL;
  url[0] = 'd';
  url[1] = '\0';
  return url;
}

bool qps_canvas_write(const qps_canvas_t *cvs, const char *path) {
  (void)cvs;
  (void)path;
  return nondet_bool();
}

/* --- Harness entry point --- */

int main(void) {
  g_context2d_class_id = 1;
  g_canvas_class_id = 2;

  JSContext *ctx = NULL;
  JSValueConst this_val = JS_UNDEFINED;
  JSValueConst argv[4] = {JS_UNDEFINED, JS_UNDEFINED, JS_UNDEFINED,
                          JS_UNDEFINED};

  int argc = nondet_int();
#ifdef __CPROVER__
  __CPROVER_assume(argc >= 0 && argc <= 4);
#else
  if (argc < 0 || argc > 4) argc = 2;
#endif

  (void)js_c2d_create_image_data(ctx, this_val, argc, argv);
  (void)js_c2d_set_line_dash(ctx, this_val, argc, argv);
  (void)js_c2d_get_line_dash(ctx, this_val, argc, argv);
  (void)js_canvas_to_data_url(ctx, this_val, argc, argv);
  (void)js_canvas_write(ctx, this_val, argc, argv);

  return 0;
}
