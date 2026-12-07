#ifndef QUICKPS_CANVAS_JS_BACKEND_H_
#define QUICKPS_CANVAS_JS_BACKEND_H_

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "libquickps/canvas/status.h"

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

/* Narrow JS runtime backend operations (implemented by js_backend_qjs.cc in
 * production and tests/cbmc/stubs/js_backend_stub.cc in formal verification).
 */
class JsBackend {
 public:
  static JsVal Undef();
  static JsVal NullVal();
  static JsVal ExceptionVal();
  static bool IsException(JsVal v);
  static bool IsArray(JsCtx& ctx, JsVal v);
  static bool IsString(JsVal v);

  static bool ToInt32(JsCtx& ctx, JsVal v, int32_t& out);
  static bool ToUint32(JsCtx& ctx, JsVal v, uint32_t& out);
  static bool ToFloat64(JsCtx& ctx, JsVal v, double& out);

  static JsVal GetPropertyStr(JsCtx& ctx, JsVal obj,
                              const char* QPS_NONNULL prop);
  static JsVal GetPropertyU32(JsCtx& ctx, JsVal obj, uint32_t idx);
  static void SetPropertyStr(JsCtx& ctx, JsVal obj,
                             const char* QPS_NONNULL prop, JsVal val);
  static void SetPropertyU32(JsCtx& ctx, JsVal obj, uint32_t idx, JsVal val);

  static JsVal NewObject(JsCtx& ctx);
  static JsVal NewArray(JsCtx& ctx);
  static JsVal NewUint8cTypedArray(JsCtx& ctx, int32_t length);
  static JsVal NewInt32(JsCtx& ctx, int32_t v);
  static JsVal NewFloat64(JsCtx& ctx, double v);
  static JsVal NewString(JsCtx& ctx, const char* QPS_NONNULL s);

  static JsVal ThrowTypeError(JsCtx& ctx, const char* QPS_NONNULL msg);
  static JsVal ThrowRangeError(JsCtx& ctx, const char* QPS_NONNULL msg);
  static JsVal ThrowInternalError(JsCtx& ctx, const char* QPS_NONNULL fmt,
                                  const char* QPS_NONNULL arg);
  static JsVal ThrowOom(JsCtx& ctx);

  static const char* QPS_NULLABLE ToCString(JsCtx& ctx, JsVal v);
  static void FreeCString(JsCtx& ctx, const char* QPS_NULLABLE s);
  static void FreeValue(JsCtx& ctx, JsVal v);
};

/* RAII guard for QuickJS C-strings (calls JsBackend::FreeCString on exit). */
class JsString {
  JsCtx* QPS_NONNULL ctx_;  // Pointer (not ref) for CBMC C++11 compatibility.
  const char* QPS_NULLABLE ptr_;

 public:
  JsString(JsCtx& ctx, JsVal v)
      : ctx_(&ctx), ptr_(JsBackend::ToCString(ctx, v)) {}
  ~JsString() {
    if (ptr_ != nullptr) {
      JsBackend::FreeCString(*ctx_, ptr_);
    }
  }
  JsString(const JsString&) = delete;
  JsString& operator=(const JsString&) = delete;

  const char* QPS_NULLABLE c_str() const { return ptr_; }
  bool ok() const { return ptr_ != nullptr; }
};

/* RAII guard for owned JSValue references (frees on scope exit unless released
 * to caller or transferred into set_property_*). */
class JsOwnedVal {
  JsCtx* QPS_NONNULL ctx_;  // Pointer (not ref) for CBMC C++11 compatibility.
  JsVal val_;
  bool owned_;

 public:
  JsOwnedVal(JsCtx& ctx, JsVal v) : ctx_(&ctx), val_(v), owned_(true) {}
  ~JsOwnedVal() {
    if (owned_) {
      JsBackend::FreeValue(*ctx_, val_);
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

class JsDashBuf {
  double* QPS_NULLABLE data_;
  size_t count_;

 public:
  JsDashBuf() : data_(nullptr), count_(0) {}
  JsDashBuf(double* QPS_NULLABLE p, size_t count) : data_(p), count_(count) {}
  ~JsDashBuf() { free(data_); }
  JsDashBuf(const JsDashBuf&) = delete;
  JsDashBuf& operator=(const JsDashBuf&) = delete;

  double* QPS_NULLABLE data() const { return data_; }
  size_t size() const { return count_; }
  bool ok() const { return data_ != nullptr; }
  double& operator[](size_t i) const { return data_[i]; }

  void reset(double* QPS_NULLABLE p = nullptr, size_t count = 0) {
    if (data_ != p) {
      free(data_);
      data_ = p;
    }
    count_ = p != nullptr ? count : 0;
  }

  void swap(JsDashBuf& other) {
    double* tmp_p = data_;
    data_ = other.data_;
    other.data_ = tmp_p;
    size_t tmp_c = count_;
    count_ = other.count_;
    other.count_ = tmp_c;
  }
};

class JsDataUrl {
  char* QPS_NULLABLE ptr_;

 public:
  JsDataUrl() : ptr_(nullptr) {}
  explicit JsDataUrl(char* QPS_NULLABLE p) : ptr_(p) {}
  ~JsDataUrl() { free(ptr_); }
  JsDataUrl(const JsDataUrl&) = delete;
  JsDataUrl& operator=(const JsDataUrl&) = delete;

  char* QPS_NULLABLE get() const { return ptr_; }
  const char* QPS_NULLABLE c_str() const { return ptr_; }
  bool ok() const { return ptr_ != nullptr; }
  char& operator[](size_t i) const { return ptr_[i]; }

  void reset(char* QPS_NULLABLE p = nullptr) {
    if (ptr_ != p) {
      free(ptr_);
      ptr_ = p;
    }
  }

  void swap(JsDataUrl& other) {
    char* tmp = ptr_;
    ptr_ = other.ptr_;
    other.ptr_ = tmp;
  }
};

/* Narrow Canvas/Context2D backend operations (zero Blend2D headers). */
class CanvasBackend {
 public:
  static void SetLineDash(Context2dHandle& c2d,
                          const double* QPS_NULLABLE segments, size_t count);
  QPS_NODISCARD static qps::Status GetLineDash(const Context2dHandle& c2d,
                                               JsDashBuf& out_segs);
  QPS_NODISCARD static qps::Status ToDataUrl(const CanvasHandle& cvs,
                                             const char* QPS_NULLABLE type,
                                             JsDataUrl& out_url);
  QPS_NODISCARD static qps::Status WriteFile(const CanvasHandle& cvs,
                                             const char* QPS_NONNULL path);
};

}  // namespace qps

#endif  // QUICKPS_CANVAS_JS_BACKEND_H_
