#include <quickjs.h>
#include <string.h>

#include "libquickps/canvas/context.h"
#include "libquickps/canvas/js_backend.h"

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

JsVal JsBackend::Undef() { return JsVal{0, JS_TAG_UNDEFINED}; }
JsVal JsBackend::NullVal() { return JsVal{0, JS_TAG_NULL}; }
JsVal JsBackend::ExceptionVal() { return JsVal{0, JS_TAG_EXCEPTION}; }

bool JsBackend::IsException(JsVal v) { return JS_IsException(to_qjs(v)) != 0; }

bool JsBackend::IsArray(JsCtx& ctx, JsVal v) {
  return JS_IsArray(as_qjs_ctx(ctx), to_qjs(v)) > 0;
}

bool JsBackend::IsString(JsVal v) { return JS_IsString(to_qjs(v)) != 0; }

bool JsBackend::ToInt32(JsCtx& ctx, JsVal v, int32_t& out) {
  return JS_ToInt32(as_qjs_ctx(ctx), &out, to_qjs(v)) == 0;
}

bool JsBackend::ToUint32(JsCtx& ctx, JsVal v, uint32_t& out) {
  return JS_ToUint32(as_qjs_ctx(ctx), &out, to_qjs(v)) == 0;
}

bool JsBackend::ToFloat64(JsCtx& ctx, JsVal v, double& out) {
  return JS_ToFloat64(as_qjs_ctx(ctx), &out, to_qjs(v)) == 0;
}

JsVal JsBackend::GetPropertyStr(JsCtx& ctx, JsVal obj, const char* prop) {
  return from_qjs(JS_GetPropertyStr(as_qjs_ctx(ctx), to_qjs(obj), prop));
}

JsVal JsBackend::GetPropertyU32(JsCtx& ctx, JsVal obj, uint32_t idx) {
  return from_qjs(JS_GetPropertyUint32(as_qjs_ctx(ctx), to_qjs(obj), idx));
}

void JsBackend::SetPropertyStr(JsCtx& ctx, JsVal obj, const char* prop,
                               JsVal val) {
  JS_SetPropertyStr(as_qjs_ctx(ctx), to_qjs(obj), prop, to_qjs(val));
}

void JsBackend::SetPropertyU32(JsCtx& ctx, JsVal obj, uint32_t idx, JsVal val) {
  JS_SetPropertyUint32(as_qjs_ctx(ctx), to_qjs(obj), idx, to_qjs(val));
}

JsVal JsBackend::NewObject(JsCtx& ctx) {
  return from_qjs(JS_NewObject(as_qjs_ctx(ctx)));
}

JsVal JsBackend::NewArray(JsCtx& ctx) {
  return from_qjs(JS_NewArray(as_qjs_ctx(ctx)));
}

JsVal JsBackend::NewUint8cTypedArray(JsCtx& ctx, int32_t length) {
  JSContext* qctx = as_qjs_ctx(ctx);
  JSValue len_val = JS_NewInt32(qctx, length);
  JSValue ta = JS_NewTypedArray(qctx, 1, &len_val, JS_TYPED_ARRAY_UINT8C);
  JS_FreeValue(qctx, len_val);
  return from_qjs(ta);
}

JsVal JsBackend::NewInt32(JsCtx& ctx, int32_t v) {
  return from_qjs(JS_NewInt32(as_qjs_ctx(ctx), v));
}

JsVal JsBackend::NewFloat64(JsCtx& ctx, double v) {
  return from_qjs(JS_NewFloat64(as_qjs_ctx(ctx), v));
}

JsVal JsBackend::NewString(JsCtx& ctx, const char* s) {
  return from_qjs(JS_NewString(as_qjs_ctx(ctx), s));
}

JsVal JsBackend::ThrowTypeError(JsCtx& ctx, const char* msg) {
  return from_qjs(JS_ThrowTypeError(as_qjs_ctx(ctx), "%s", msg));
}

JsVal JsBackend::ThrowRangeError(JsCtx& ctx, const char* msg) {
  return from_qjs(JS_ThrowRangeError(as_qjs_ctx(ctx), "%s", msg));
}

JsVal JsBackend::ThrowInternalError(JsCtx& ctx, const char* fmt,
                                    const char* arg) {
  return from_qjs(JS_ThrowInternalError(as_qjs_ctx(ctx), fmt, arg));
}

JsVal JsBackend::ThrowOom(JsCtx& ctx) {
  return from_qjs(JS_ThrowOutOfMemory(as_qjs_ctx(ctx)));
}

const char* JsBackend::ToCString(JsCtx& ctx, JsVal v) {
  return JS_ToCString(as_qjs_ctx(ctx), to_qjs(v));
}

void JsBackend::FreeCString(JsCtx& ctx, const char* s) {
  JS_FreeCString(as_qjs_ctx(ctx), s);
}

void JsBackend::FreeValue(JsCtx& ctx, JsVal v) {
  JS_FreeValue(as_qjs_ctx(ctx), to_qjs(v));
}

void CanvasBackend::SetLineDash(Context2dHandle& c2d, const double* segments,
                                size_t count) {
  ContextSetLineDash(reinterpret_cast<Context&>(c2d), segments, count);
}

qps::Status CanvasBackend::GetLineDash(const Context2dHandle& c2d,
                                       JsDashBuf& out_segs) {
  out_segs.reset();
  LineDashBuf segs;
  qps::Status err =
      ContextGetLineDash(reinterpret_cast<const Context&>(c2d), segs);
  if (err != qps::kOk) {
    return err;
  }
  size_t n = segs.size();
  out_segs.reset(segs.release(), n);
  return qps::kOk;
}

qps::Status CanvasBackend::ToDataUrl(const CanvasHandle& cvs, const char* type,
                                     JsDataUrl& out_url) {
  out_url.reset();
  DataUrl url;
  qps::Status err =
      CanvasToDataUrl(reinterpret_cast<const Canvas&>(cvs), type, url);
  if (err != qps::kOk) {
    return err;
  }
  out_url.reset(url.release());
  return qps::kOk;
}

qps::Status CanvasBackend::WriteFile(const CanvasHandle& cvs,
                                     const char* path) {
  return CanvasWrite(reinterpret_cast<const Canvas&>(cvs), path) ? qps::kOk
                                                                 : qps::kErrIo;
}

}  // namespace qps
