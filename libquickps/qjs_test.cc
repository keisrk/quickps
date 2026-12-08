#include "libquickps/qjs.h"

#include <gtest/gtest.h>
#include <quickjs.h>

namespace {

class QjsGuardTest : public ::testing::Test {
 protected:
  void SetUp() override {
    rt_ = JS_NewRuntime();
    ctx_ = JS_NewContext(rt_);
  }
  void TearDown() override {
    JS_FreeContext(ctx_);
    JS_FreeRuntime(rt_);
  }

  JSRuntime* rt_ = nullptr;
  JSContext* ctx_ = nullptr;
};

TEST_F(QjsGuardTest, ValueHelpersAndPredicates) {
  qps::JsValGuard def(*ctx_);
  EXPECT_TRUE(def.is_undefined());
  EXPECT_FALSE(def.is_null());
  EXPECT_FALSE(def.is_exception());
  EXPECT_FALSE(def.is_object());

  qps::JsValGuard null_val(*ctx_, qps::JsNull());
  EXPECT_TRUE(null_val.is_null());

  qps::JsValGuard exc(*ctx_, qps::JsException());
  EXPECT_TRUE(exc.is_exception());

  qps::JsValGuard obj(*ctx_, JS_NewObject(ctx_));
  EXPECT_TRUE(obj.is_object());
}

TEST_F(QjsGuardTest, ValGuardResetAndRelease) {
  qps::JsValGuard obj(*ctx_, JS_NewObject(ctx_));
  ASSERT_TRUE(obj.is_object());

  // Reset replaces the previous owned object without leaking.
  obj.reset(JS_NewString(ctx_, "hello"));
  EXPECT_FALSE(obj.is_object());

  JSValue raw = obj.release();
  EXPECT_TRUE(obj.is_undefined());

  qps::JsStrGuard str(*ctx_, raw);
  ASSERT_TRUE(str.ok());
  EXPECT_STREQ(str.c_str(), "hello");

  JS_FreeValue(ctx_, raw);
}

}  // namespace
