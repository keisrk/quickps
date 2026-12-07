#include <stdlib.h>

#include "libquickps/canvas/js_backend.h"

extern "C" {
int32_t nondet_int32(void);
uint32_t nondet_uint32(void);
double nondet_double(void);
bool nondet_bool(void);
}

namespace qps {

static void verify_assume(bool cond) {
#ifdef __CPROVER__
  __CPROVER_assume(cond);
#else
  (void)cond;
#endif
}

static JsVal make_val(int64_t tag) {
  JsVal v;
  v.payload = 0;
  v.tag = tag;
  return v;
}

static const int64_t kTagUndef = 0;
static const int64_t kTagNull = 1;
static const int64_t kTagException = -1;

JsVal JsBackend::Undef() { return make_val(kTagUndef); }
JsVal JsBackend::NullVal() { return make_val(kTagNull); }
JsVal JsBackend::ExceptionVal() { return make_val(kTagException); }

bool JsBackend::IsException(JsVal v) { return v.tag == kTagException; }

bool JsBackend::IsArray(JsCtx& ctx, JsVal v) {
  (void)ctx;
  (void)v;
  return nondet_bool();
}

bool JsBackend::IsString(JsVal v) {
  (void)v;
  return nondet_bool();
}

bool JsBackend::ToInt32(JsCtx& ctx, JsVal v, int32_t& out) {
  (void)ctx;
  (void)v;
  if (nondet_bool()) {
    return false;
  }
  out = nondet_int32();
  return true;
}

bool JsBackend::ToUint32(JsCtx& ctx, JsVal v, uint32_t& out) {
  (void)ctx;
  (void)v;
  if (nondet_bool()) {
    return false;
  }
  uint32_t val = nondet_uint32();
  verify_assume(val <= 4u);
  out = val;
  return true;
}

bool JsBackend::ToFloat64(JsCtx& ctx, JsVal v, double& out) {
  (void)ctx;
  (void)v;
  if (nondet_bool()) {
    return false;
  }
  out = nondet_double();
  return true;
}

JsVal JsBackend::GetPropertyStr(JsCtx& ctx, JsVal obj, const char* prop) {
  (void)ctx;
  (void)obj;
  (void)prop;
  return Undef();
}

JsVal JsBackend::GetPropertyU32(JsCtx& ctx, JsVal obj, uint32_t idx) {
  (void)ctx;
  (void)obj;
  (void)idx;
  return Undef();
}

void JsBackend::SetPropertyStr(JsCtx& ctx, JsVal obj, const char* prop,
                               JsVal val) {
  (void)ctx;
  (void)obj;
  (void)prop;
  (void)val;
}

void JsBackend::SetPropertyU32(JsCtx& ctx, JsVal obj, uint32_t idx, JsVal val) {
  (void)ctx;
  (void)obj;
  (void)idx;
  (void)val;
}

JsVal JsBackend::NewObject(JsCtx& ctx) {
  (void)ctx;
  return Undef();
}

JsVal JsBackend::NewArray(JsCtx& ctx) {
  (void)ctx;
  return Undef();
}

JsVal JsBackend::NewUint8cTypedArray(JsCtx& ctx, int32_t length) {
  (void)ctx;
  (void)length;
  return nondet_bool() ? ExceptionVal() : Undef();
}

JsVal JsBackend::NewInt32(JsCtx& ctx, int32_t v) {
  (void)ctx;
  (void)v;
  return Undef();
}

JsVal JsBackend::NewFloat64(JsCtx& ctx, double v) {
  (void)ctx;
  (void)v;
  return Undef();
}

JsVal JsBackend::NewString(JsCtx& ctx, const char* s) {
  (void)ctx;
  (void)s;
  return Undef();
}

JsVal JsBackend::ThrowTypeError(JsCtx& ctx, const char* msg) {
  (void)ctx;
  (void)msg;
  return ExceptionVal();
}

JsVal JsBackend::ThrowRangeError(JsCtx& ctx, const char* msg) {
  (void)ctx;
  (void)msg;
  return ExceptionVal();
}

JsVal JsBackend::ThrowInternalError(JsCtx& ctx, const char* fmt,
                                    const char* arg) {
  (void)ctx;
  (void)fmt;
  (void)arg;
  return ExceptionVal();
}

JsVal JsBackend::ThrowOom(JsCtx& ctx) {
  (void)ctx;
  return ExceptionVal();
}

const char* JsBackend::ToCString(JsCtx& ctx, JsVal v) {
  (void)ctx;
  (void)v;
  char* s = static_cast<char*>(malloc(4u));
  if (s == nullptr) {
    return nullptr;
  }
  s[0] = 'a';
  s[1] = '\0';
  return s;
}

void JsBackend::FreeCString(JsCtx& ctx, const char* s) {
  (void)ctx;
  free(const_cast<char*>(s));
}

void JsBackend::FreeValue(JsCtx& ctx, JsVal v) {
  (void)ctx;
  (void)v;
}

void CanvasBackend::SetLineDash(Context2dHandle& c2d, const double* segments,
                                size_t count) {
  (void)c2d;
  (void)segments;
  (void)count;
}

qps::Status CanvasBackend::GetLineDash(const Context2dHandle& c2d,
                                       UniquePtr<double>& out_segs,
                                       size_t& out_count) {
  (void)c2d;
  out_segs.reset();
  out_count = 0;
  uint32_t n = nondet_uint32();
  verify_assume(n <= 4u);
  if (n == 0) {
    return qps::kOk;
  }
  UniquePtr<double> tmp(
      static_cast<double*>(malloc(static_cast<size_t>(n) * sizeof(double))));
  if (!tmp.ok()) {
    return qps::kErrOom;
  }
  for (uint32_t i = 0; i < n; i++) {
    tmp[i] = 1.0;
  }
  out_segs.swap(tmp);
  out_count = n;
  return qps::kOk;
}

qps::Status CanvasBackend::ToDataUrl(const CanvasHandle& cvs, const char* type,
                                     UniqueCString& out_url) {
  (void)cvs;
  (void)type;
  out_url.reset();
  UniqueCString tmp(static_cast<char*>(malloc(8u)));
  if (!tmp.ok()) {
    return qps::kErrOom;
  }
  tmp[0] = 'd';
  tmp[1] = '\0';
  out_url.swap(tmp);
  return qps::kOk;
}

qps::Status CanvasBackend::WriteFile(const CanvasHandle& cvs,
                                     const char* path) {
  (void)cvs;
  (void)path;
  return nondet_bool() ? qps::kOk : qps::kErrIo;
}

}  // namespace qps
