#ifndef QUICKPS_CANVAS_JS_BACKEND_HPP_
#define QUICKPS_CANVAS_JS_BACKEND_HPP_

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

namespace qps {

/* Opaque value carrier matching 64-bit QuickJS JSValue layout without exposing
 * <quickjs.h> to verified modules. */
struct JsVal {
  uint64_t payload;
  int64_t tag;
};

/* Opaque context/canvas handles. */
struct JsCtx;
struct CanvasHandle;
struct Context2dHandle;

/* RAII wrapper for malloc-owned buffers (CBMC + ESBMC safe). */
template <typename T>
class OwnedBuf {
  T* ptr_;

 public:
  OwnedBuf() : ptr_(nullptr) {}
  explicit OwnedBuf(T* p) : ptr_(p) {}
  ~OwnedBuf() { free(ptr_); }
  OwnedBuf(const OwnedBuf&) = delete;
  OwnedBuf& operator=(const OwnedBuf&) = delete;

  T* get() const { return ptr_; }
  bool ok() const { return ptr_ != nullptr; }
  T& operator[](size_t i) const { return ptr_[i]; }
};

/* Narrow JS runtime backend operations (implemented by js_backend_qjs.cpp in
 * production and verify/js_backend_stub.cpp in formal verification). */
class JsBackend {
 public:
  static JsVal undef();
  static JsVal null_val();
  static JsVal exception_val();
  static bool is_exception(JsVal v);
  static bool is_array(JsCtx* ctx, JsVal v);
  static bool is_string(JsVal v);

  static bool to_int32(JsCtx* ctx, int32_t* out, JsVal v);
  static bool to_uint32(JsCtx* ctx, uint32_t* out, JsVal v);
  static bool to_float64(JsCtx* ctx, double* out, JsVal v);

  static JsVal get_property_str(JsCtx* ctx, JsVal obj, const char* prop);
  static JsVal get_property_u32(JsCtx* ctx, JsVal obj, uint32_t idx);
  static void set_property_str(JsCtx* ctx, JsVal obj, const char* prop,
                               JsVal val);
  static void set_property_u32(JsCtx* ctx, JsVal obj, uint32_t idx, JsVal val);

  static JsVal new_object(JsCtx* ctx);
  static JsVal new_array(JsCtx* ctx);
  static JsVal new_uint8c_typed_array(JsCtx* ctx, int32_t length);
  static JsVal new_int32(JsCtx* ctx, int32_t v);
  static JsVal new_float64(JsCtx* ctx, double v);
  static JsVal new_string(JsCtx* ctx, const char* s);

  static JsVal throw_type_error(JsCtx* ctx, const char* msg);
  static JsVal throw_range_error(JsCtx* ctx, const char* msg);
  static JsVal throw_internal_error(JsCtx* ctx, const char* fmt,
                                    const char* arg);
  static JsVal throw_oom(JsCtx* ctx);

  static const char* to_cstring(JsCtx* ctx, JsVal v);
  static void free_cstring(JsCtx* ctx, const char* s);
  static void free_value(JsCtx* ctx, JsVal v);
};

/* RAII guard for QuickJS C-strings (calls JsBackend::free_cstring on exit). */
class JsString {
  JsCtx* ctx_;
  const char* ptr_;

 public:
  JsString(JsCtx* ctx, JsVal v)
      : ctx_(ctx), ptr_(JsBackend::to_cstring(ctx, v)) {}
  ~JsString() {
    if (ptr_ != nullptr) {
      JsBackend::free_cstring(ctx_, ptr_);
    }
  }
  JsString(const JsString&) = delete;
  JsString& operator=(const JsString&) = delete;

  const char* c_str() const { return ptr_; }
  bool ok() const { return ptr_ != nullptr; }
};

/* RAII guard for owned JSValue references (frees on scope exit unless released
 * to caller or transferred into set_property_*). */
class JsOwnedVal {
  JsCtx* ctx_;
  JsVal val_;
  bool owned_;

 public:
  JsOwnedVal(JsCtx* ctx, JsVal v) : ctx_(ctx), val_(v), owned_(true) {}
  ~JsOwnedVal() {
    if (owned_) {
      JsBackend::free_value(ctx_, val_);
    }
  }
  JsOwnedVal(const JsOwnedVal&) = delete;
  JsOwnedVal& operator=(const JsOwnedVal&) = delete;

  JsVal get() const { return val_; }
  JsVal release() {
    owned_ = false;
    return val_;
  }
};

/* Narrow Canvas/Context2D backend operations (zero Blend2D headers). */
class CanvasBackend {
 public:
  static void set_line_dash(Context2dHandle* c2d, const double* segments,
                            size_t count);
  static double* get_line_dash(const Context2dHandle* c2d, size_t* out_count);
  static char* to_data_url(const CanvasHandle* cvs, const char* type);
  static bool write_file(const CanvasHandle* cvs, const char* path);
};

}  // namespace qps

#endif  // QUICKPS_CANVAS_JS_BACKEND_HPP_
