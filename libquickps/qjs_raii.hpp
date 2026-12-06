#ifndef QUICKPS_QJS_RAII_HPP_
#define QUICKPS_QJS_RAII_HPP_

#include <quickjs.h>

namespace qps {

inline JSValue js_mkval(int64_t tag, uint64_t u64 = 0) {
  JSValue v;
  v.u.uint64 = u64;
  v.tag = tag;
  return v;
}

inline JSValue js_undef() { return js_mkval(JS_TAG_UNDEFINED); }
inline JSValue js_null() { return js_mkval(JS_TAG_NULL); }
inline JSValue js_exception() { return js_mkval(JS_TAG_EXCEPTION); }

/* RAII guard for owned QuickJS JSValue references. */
class JsValGuard {
  JSContext* ctx_;
  JSValue val_;

 public:
  explicit JsValGuard(JSContext* ctx) : ctx_(ctx), val_(js_undef()) {}
  JsValGuard(JSContext* ctx, JSValue v) : ctx_(ctx), val_(v) {}
  ~JsValGuard() {
    if (ctx_ != nullptr) {
      JS_FreeValue(ctx_, val_);
    }
  }
  JsValGuard(const JsValGuard&) = delete;
  JsValGuard& operator=(const JsValGuard&) = delete;

  JSValue get() const { return val_; }
  JSValue* slot() { return &val_; }
  bool is_exception() const { return JS_IsException(val_) != 0; }
  bool is_null() const { return JS_IsNull(val_) != 0; }
  bool is_undefined() const { return JS_IsUndefined(val_) != 0; }
  bool is_object() const { return JS_IsObject(val_) != 0; }

  JSValue release() {
    JSValue out = val_;
    val_ = js_undef();
    return out;
  }

  void reset(JSValue v) {
    if (ctx_ != nullptr) {
      JS_FreeValue(ctx_, val_);
    }
    val_ = v;
  }
};

/* RAII guard for QuickJS C-strings (JS_ToCString / JS_FreeCString). */
class JsStrGuard {
  JSContext* ctx_;
  const char* ptr_;

 public:
  JsStrGuard(JSContext* ctx, JSValueConst v)
      : ctx_(ctx), ptr_(JS_ToCString(ctx, v)) {}
  ~JsStrGuard() {
    if (ptr_ != nullptr) {
      JS_FreeCString(ctx_, ptr_);
    }
  }
  JsStrGuard(const JsStrGuard&) = delete;
  JsStrGuard& operator=(const JsStrGuard&) = delete;

  const char* c_str() const { return ptr_; }
  bool ok() const { return ptr_ != nullptr; }
};

}  // namespace qps

#endif  // QUICKPS_QJS_RAII_HPP_
