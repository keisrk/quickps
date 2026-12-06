#ifndef QUICKPS_CANVAS_JS_BACKEND_H_
#define QUICKPS_CANVAS_JS_BACKEND_H_

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "libquickps/canvas/status.h"
#include "libquickps/owned.h"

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

  static JsVal GetPropertyStr(JsCtx& ctx, JsVal obj, const char* prop);
  static JsVal GetPropertyU32(JsCtx& ctx, JsVal obj, uint32_t idx);
  static void SetPropertyStr(JsCtx& ctx, JsVal obj, const char* prop,
                             JsVal val);
  static void SetPropertyU32(JsCtx& ctx, JsVal obj, uint32_t idx, JsVal val);

  static JsVal NewObject(JsCtx& ctx);
  static JsVal NewArray(JsCtx& ctx);
  static JsVal NewUint8cTypedArray(JsCtx& ctx, int32_t length);
  static JsVal NewInt32(JsCtx& ctx, int32_t v);
  static JsVal NewFloat64(JsCtx& ctx, double v);
  static JsVal NewString(JsCtx& ctx, const char* s);

  static JsVal ThrowTypeError(JsCtx& ctx, const char* msg);
  static JsVal ThrowRangeError(JsCtx& ctx, const char* msg);
  static JsVal ThrowInternalError(JsCtx& ctx, const char* fmt, const char* arg);
  static JsVal ThrowOom(JsCtx& ctx);

  static const char* ToCString(JsCtx& ctx, JsVal v);
  static void FreeCString(JsCtx& ctx, const char* s);
  static void FreeValue(JsCtx& ctx, JsVal v);
};

/* RAII guard for QuickJS C-strings (calls JsBackend::FreeCString on exit). */
class JsString {
  JsCtx* ctx_;  // Pointer (not ref) for CBMC C++11 compatibility.
  const char* ptr_;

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

  const char* c_str() const { return ptr_; }
  bool ok() const { return ptr_ != nullptr; }
};

/* RAII guard for owned JSValue references (frees on scope exit unless released
 * to caller or transferred into set_property_*). */
class JsOwnedVal {
  JsCtx* ctx_;  // Pointer (not ref) for CBMC C++11 compatibility.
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

/* Narrow Canvas/Context2D backend operations (zero Blend2D headers). */
class CanvasBackend {
 public:
  static void SetLineDash(Context2dHandle& c2d, const double* segments,
                          size_t count);
  QPS_NODISCARD static qps::Status GetLineDash(const Context2dHandle& c2d,
                                               OwnedBuf<double>& out_segs,
                                               size_t& out_count);
  QPS_NODISCARD static qps::Status ToDataUrl(const CanvasHandle& cvs,
                                             const char* type,
                                             OwnedBuf<char>& out_url);
  QPS_NODISCARD static qps::Status WriteFile(const CanvasHandle& cvs,
                                             const char* path);
};

}  // namespace qps

#endif  // QUICKPS_CANVAS_JS_BACKEND_H_
