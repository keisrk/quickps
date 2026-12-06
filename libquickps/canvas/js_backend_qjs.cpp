#include <libquickps/canvas/context.h>
#include <libquickps/canvas/facade_ops_c.h>
#include <quickjs.h>
#include <string.h>

#include <libquickps/canvas/facade_ops.hpp>
#include <libquickps/canvas/js_backend.hpp>

namespace qps {

namespace {

static_assert(sizeof(JsVal) == sizeof(JSValue),
              "JsVal must match JSValue size");

JSContext* as_qjs_ctx(JsCtx& ctx) { return reinterpret_cast<JSContext*>(&ctx); }

JSValue to_qjs(JsVal v) {
  JSValue out;
  memcpy(&out, &v, sizeof(out));
  return out;
}

JsVal from_qjs(JSValue v) {
  JsVal out;
  memcpy(&out, &v, sizeof(out));
  return out;
}

}  // namespace

JsVal JsBackend::undef() { return JsVal{0, JS_TAG_UNDEFINED}; }
JsVal JsBackend::null_val() { return JsVal{0, JS_TAG_NULL}; }
JsVal JsBackend::exception_val() { return JsVal{0, JS_TAG_EXCEPTION}; }

bool JsBackend::is_exception(JsVal v) { return JS_IsException(to_qjs(v)) != 0; }

bool JsBackend::is_array(JsCtx& ctx, JsVal v) {
  return JS_IsArray(as_qjs_ctx(ctx), to_qjs(v)) > 0;
}

bool JsBackend::is_string(JsVal v) { return JS_IsString(to_qjs(v)) != 0; }

bool JsBackend::to_int32(JsCtx& ctx, JsVal v, int32_t& out) {
  return JS_ToInt32(as_qjs_ctx(ctx), &out, to_qjs(v)) == 0;
}

bool JsBackend::to_uint32(JsCtx& ctx, JsVal v, uint32_t& out) {
  return JS_ToUint32(as_qjs_ctx(ctx), &out, to_qjs(v)) == 0;
}

bool JsBackend::to_float64(JsCtx& ctx, JsVal v, double& out) {
  return JS_ToFloat64(as_qjs_ctx(ctx), &out, to_qjs(v)) == 0;
}

JsVal JsBackend::get_property_str(JsCtx& ctx, JsVal obj, const char* prop) {
  return from_qjs(JS_GetPropertyStr(as_qjs_ctx(ctx), to_qjs(obj), prop));
}

JsVal JsBackend::get_property_u32(JsCtx& ctx, JsVal obj, uint32_t idx) {
  return from_qjs(JS_GetPropertyUint32(as_qjs_ctx(ctx), to_qjs(obj), idx));
}

void JsBackend::set_property_str(JsCtx& ctx, JsVal obj, const char* prop,
                                 JsVal val) {
  JS_SetPropertyStr(as_qjs_ctx(ctx), to_qjs(obj), prop, to_qjs(val));
}

void JsBackend::set_property_u32(JsCtx& ctx, JsVal obj, uint32_t idx,
                                 JsVal val) {
  JS_SetPropertyUint32(as_qjs_ctx(ctx), to_qjs(obj), idx, to_qjs(val));
}

JsVal JsBackend::new_object(JsCtx& ctx) {
  return from_qjs(JS_NewObject(as_qjs_ctx(ctx)));
}

JsVal JsBackend::new_array(JsCtx& ctx) {
  return from_qjs(JS_NewArray(as_qjs_ctx(ctx)));
}

JsVal JsBackend::new_uint8c_typed_array(JsCtx& ctx, int32_t length) {
  JSContext* qctx = as_qjs_ctx(ctx);
  JSValue len_val = JS_NewInt32(qctx, length);
  JSValue ta = JS_NewTypedArray(qctx, 1, &len_val, JS_TYPED_ARRAY_UINT8C);
  JS_FreeValue(qctx, len_val);
  return from_qjs(ta);
}

JsVal JsBackend::new_int32(JsCtx& ctx, int32_t v) {
  return from_qjs(JS_NewInt32(as_qjs_ctx(ctx), v));
}

JsVal JsBackend::new_float64(JsCtx& ctx, double v) {
  return from_qjs(JS_NewFloat64(as_qjs_ctx(ctx), v));
}

JsVal JsBackend::new_string(JsCtx& ctx, const char* s) {
  return from_qjs(JS_NewString(as_qjs_ctx(ctx), s));
}

JsVal JsBackend::throw_type_error(JsCtx& ctx, const char* msg) {
  return from_qjs(JS_ThrowTypeError(as_qjs_ctx(ctx), "%s", msg));
}

JsVal JsBackend::throw_range_error(JsCtx& ctx, const char* msg) {
  return from_qjs(JS_ThrowRangeError(as_qjs_ctx(ctx), "%s", msg));
}

JsVal JsBackend::throw_internal_error(JsCtx& ctx, const char* fmt,
                                      const char* arg) {
  return from_qjs(JS_ThrowInternalError(as_qjs_ctx(ctx), fmt, arg));
}

JsVal JsBackend::throw_oom(JsCtx& ctx) {
  return from_qjs(JS_ThrowOutOfMemory(as_qjs_ctx(ctx)));
}

const char* JsBackend::to_cstring(JsCtx& ctx, JsVal v) {
  return JS_ToCString(as_qjs_ctx(ctx), to_qjs(v));
}

void JsBackend::free_cstring(JsCtx& ctx, const char* s) {
  JS_FreeCString(as_qjs_ctx(ctx), s);
}

void JsBackend::free_value(JsCtx& ctx, JsVal v) {
  JS_FreeValue(as_qjs_ctx(ctx), to_qjs(v));
}

void CanvasBackend::set_line_dash(Context2dHandle& c2d, const double* segments,
                                  size_t count) {
  qps_context_set_line_dash(reinterpret_cast<qps_context_t*>(&c2d), segments,
                            count);
}

qps_status_t CanvasBackend::get_line_dash(const Context2dHandle& c2d,
                                          OwnedBuf<double>& out_segs,
                                          size_t& out_count) {
  out_segs.reset();
  out_count = 0;
  size_t count = 0;
  double* raw = qps_context_get_line_dash(
      reinterpret_cast<const qps_context_t*>(&c2d), &count);
  out_segs.reset(raw);
  out_count = count;
  return QPS_OK;
}

qps_status_t CanvasBackend::to_data_url(const CanvasHandle& cvs,
                                        const char* type,
                                        OwnedBuf<char>& out_url) {
  out_url.reset(qps_canvas_to_data_url(
      reinterpret_cast<const qps_canvas_t*>(&cvs), type));
  return out_url.ok() ? QPS_OK : QPS_ERR_OOM;
}

qps_status_t CanvasBackend::write_file(const CanvasHandle& cvs,
                                       const char* path) {
  return qps_canvas_write(reinterpret_cast<const qps_canvas_t*>(&cvs), path)
             ? QPS_OK
             : QPS_ERR_IO;
}

}  // namespace qps

extern "C" {

static qps::JsCtx& wrap_ctx(JSContext* ctx) {
  return *reinterpret_cast<qps::JsCtx*>(ctx);
}

static JSValue unwrap_val(qps::JsVal v) {
  JSValue out;
  memcpy(&out, &v, sizeof(out));
  return out;
}

static const qps::JsVal* wrap_argv(JSValueConst* argv) {
  static_assert(sizeof(qps::JsVal) == sizeof(JSValueConst),
                "JsVal layout must match JSValueConst");
  return reinterpret_cast<const qps::JsVal*>(argv);
}

JSValue qps_facade_op_c2d_create_image_data(JSContext* ctx, int argc,
                                            JSValueConst* argv) {
  if (ctx == nullptr) {
    return unwrap_val(qps::JsBackend::exception_val());
  }
  return unwrap_val(
      qps::facade_c2d_create_image_data(wrap_ctx(ctx), argc, wrap_argv(argv)));
}

JSValue qps_facade_op_c2d_set_line_dash(JSContext* ctx, qps_context_t* c2d,
                                        int argc, JSValueConst* argv) {
  if (ctx == nullptr || c2d == nullptr) {
    return unwrap_val(qps::JsBackend::exception_val());
  }
  return unwrap_val(qps::facade_c2d_set_line_dash(
      wrap_ctx(ctx), *reinterpret_cast<qps::Context2dHandle*>(c2d), argc,
      wrap_argv(argv)));
}

JSValue qps_facade_op_c2d_get_line_dash(JSContext* ctx,
                                        const qps_context_t* c2d, int argc) {
  if (ctx == nullptr || c2d == nullptr) {
    return unwrap_val(qps::JsBackend::exception_val());
  }
  return unwrap_val(qps::facade_c2d_get_line_dash(
      wrap_ctx(ctx), *reinterpret_cast<const qps::Context2dHandle*>(c2d),
      argc));
}

JSValue qps_facade_op_canvas_to_data_url(JSContext* ctx,
                                         const qps_canvas_t* cvs, int argc,
                                         JSValueConst* argv) {
  if (ctx == nullptr || cvs == nullptr) {
    return unwrap_val(qps::JsBackend::exception_val());
  }
  return unwrap_val(qps::facade_canvas_to_data_url(
      wrap_ctx(ctx), *reinterpret_cast<const qps::CanvasHandle*>(cvs), argc,
      wrap_argv(argv)));
}

JSValue qps_facade_op_canvas_write(JSContext* ctx, const qps_canvas_t* cvs,
                                   int argc, JSValueConst* argv) {
  if (ctx == nullptr || cvs == nullptr) {
    return unwrap_val(qps::JsBackend::exception_val());
  }
  return unwrap_val(qps::facade_canvas_write(
      wrap_ctx(ctx), *reinterpret_cast<const qps::CanvasHandle*>(cvs), argc,
      wrap_argv(argv)));
}

}  // extern "C"
