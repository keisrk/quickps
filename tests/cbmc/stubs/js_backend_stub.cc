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

JsVal JsBackend::undef() { return make_val(kTagUndef); }
JsVal JsBackend::null_val() { return make_val(kTagNull); }
JsVal JsBackend::exception_val() { return make_val(kTagException); }

bool JsBackend::is_exception(JsVal v) { return v.tag == kTagException; }

bool JsBackend::is_array(JsCtx& ctx, JsVal v) {
  (void)ctx;
  (void)v;
  return nondet_bool();
}

bool JsBackend::is_string(JsVal v) {
  (void)v;
  return nondet_bool();
}

bool JsBackend::to_int32(JsCtx& ctx, JsVal v, int32_t& out) {
  (void)ctx;
  (void)v;
  if (nondet_bool()) {
    return false;
  }
  out = nondet_int32();
  return true;
}

bool JsBackend::to_uint32(JsCtx& ctx, JsVal v, uint32_t& out) {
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

bool JsBackend::to_float64(JsCtx& ctx, JsVal v, double& out) {
  (void)ctx;
  (void)v;
  if (nondet_bool()) {
    return false;
  }
  out = nondet_double();
  return true;
}

JsVal JsBackend::get_property_str(JsCtx& ctx, JsVal obj, const char* prop) {
  (void)ctx;
  (void)obj;
  (void)prop;
  return undef();
}

JsVal JsBackend::get_property_u32(JsCtx& ctx, JsVal obj, uint32_t idx) {
  (void)ctx;
  (void)obj;
  (void)idx;
  return undef();
}

void JsBackend::set_property_str(JsCtx& ctx, JsVal obj, const char* prop,
                                 JsVal val) {
  (void)ctx;
  (void)obj;
  (void)prop;
  (void)val;
}

void JsBackend::set_property_u32(JsCtx& ctx, JsVal obj, uint32_t idx,
                                 JsVal val) {
  (void)ctx;
  (void)obj;
  (void)idx;
  (void)val;
}

JsVal JsBackend::new_object(JsCtx& ctx) {
  (void)ctx;
  return undef();
}

JsVal JsBackend::new_array(JsCtx& ctx) {
  (void)ctx;
  return undef();
}

JsVal JsBackend::new_uint8c_typed_array(JsCtx& ctx, int32_t length) {
  (void)ctx;
  (void)length;
  return nondet_bool() ? exception_val() : undef();
}

JsVal JsBackend::new_int32(JsCtx& ctx, int32_t v) {
  (void)ctx;
  (void)v;
  return undef();
}

JsVal JsBackend::new_float64(JsCtx& ctx, double v) {
  (void)ctx;
  (void)v;
  return undef();
}

JsVal JsBackend::new_string(JsCtx& ctx, const char* s) {
  (void)ctx;
  (void)s;
  return undef();
}

JsVal JsBackend::throw_type_error(JsCtx& ctx, const char* msg) {
  (void)ctx;
  (void)msg;
  return exception_val();
}

JsVal JsBackend::throw_range_error(JsCtx& ctx, const char* msg) {
  (void)ctx;
  (void)msg;
  return exception_val();
}

JsVal JsBackend::throw_internal_error(JsCtx& ctx, const char* fmt,
                                      const char* arg) {
  (void)ctx;
  (void)fmt;
  (void)arg;
  return exception_val();
}

JsVal JsBackend::throw_oom(JsCtx& ctx) {
  (void)ctx;
  return exception_val();
}

const char* JsBackend::to_cstring(JsCtx& ctx, JsVal v) {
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

void JsBackend::free_cstring(JsCtx& ctx, const char* s) {
  (void)ctx;
  free(const_cast<char*>(s));
}

void JsBackend::free_value(JsCtx& ctx, JsVal v) {
  (void)ctx;
  (void)v;
}

void CanvasBackend::set_line_dash(Context2dHandle& c2d, const double* segments,
                                  size_t count) {
  (void)c2d;
  (void)segments;
  (void)count;
}

qps::Status CanvasBackend::get_line_dash(const Context2dHandle& c2d,
                                         OwnedBuf<double>& out_segs,
                                         size_t& out_count) {
  (void)c2d;
  out_segs.reset();
  out_count = 0;
  uint32_t n = nondet_uint32();
  verify_assume(n <= 4u);
  if (n == 0) {
    return qps::kOk;
  }
  OwnedBuf<double> tmp(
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

qps::Status CanvasBackend::to_data_url(const CanvasHandle& cvs,
                                       const char* type,
                                       OwnedBuf<char>& out_url) {
  (void)cvs;
  (void)type;
  out_url.reset();
  OwnedBuf<char> tmp(static_cast<char*>(malloc(8u)));
  if (!tmp.ok()) {
    return qps::kErrOom;
  }
  tmp[0] = 'd';
  tmp[1] = '\0';
  out_url.swap(tmp);
  return qps::kOk;
}

qps::Status CanvasBackend::write_file(const CanvasHandle& cvs,
                                      const char* path) {
  (void)cvs;
  (void)path;
  return nondet_bool() ? qps::kOk : qps::kErrIo;
}

}  // namespace qps
