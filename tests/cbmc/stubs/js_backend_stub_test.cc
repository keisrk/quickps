// Stub conformance test for tests/cbmc/stubs/js_backend_stub.cc.
// Linked against the REAL production adapter (js_backend_qjs.cc), NOT the
// stub, to verify that production satisfies every precondition, postcondition,
// and failure mode modeled by the CBMC stub.

#include <gtest/gtest.h>
#include <quickjs.h>

#include <cstdint>
#include <cstring>

#include "libquickps/canvas/context.h"
#include "libquickps/canvas/js_backend.h"

namespace {

class JsBackendConformanceTest : public ::testing::Test {
 protected:
  void SetUp() override {
    rt_ = JS_NewRuntime();
    ctx_ = JS_NewContext(rt_);
  }
  void TearDown() override {
    JS_FreeContext(ctx_);
    JS_FreeRuntime(rt_);
  }

  qps::JsCtx& js_ctx() { return *reinterpret_cast<qps::JsCtx*>(ctx_); }

  JSRuntime* rt_ = nullptr;
  JSContext* ctx_ = nullptr;
};

TEST_F(JsBackendConformanceTest, ValuePredicatesAndConversions) {
  qps::JsCtx& c = js_ctx();

  EXPECT_FALSE(qps::JsBackend::IsException(qps::JsBackend::Undef()));
  EXPECT_FALSE(qps::JsBackend::IsException(qps::JsBackend::NullVal()));
  EXPECT_TRUE(qps::JsBackend::IsException(qps::JsBackend::ExceptionVal()));

  qps::JsOwnedVal num(c, qps::JsBackend::NewInt32(c, -42));
  int32_t i32 = 0;
  ASSERT_TRUE(qps::JsBackend::ToInt32(c, num.get(), i32));
  EXPECT_EQ(i32, -42);

  qps::JsOwnedVal f64v(c, qps::JsBackend::NewFloat64(c, 12.5));
  double d = 0.0;
  ASSERT_TRUE(qps::JsBackend::ToFloat64(c, f64v.get(), d));
  EXPECT_DOUBLE_EQ(d, 12.5);

  qps::JsOwnedVal u32v(c, qps::JsBackend::NewInt32(c, 7));
  uint32_t u32 = 0;
  ASSERT_TRUE(qps::JsBackend::ToUint32(c, u32v.get(), u32));
  EXPECT_EQ(u32, 7U);

  qps::JsOwnedVal str(c, qps::JsBackend::NewString(c, "hello"));
  EXPECT_TRUE(qps::JsBackend::IsString(str.get()));
  EXPECT_FALSE(qps::JsBackend::IsArray(c, str.get()));
  {
    qps::JsString s(c, str.get());
    ASSERT_TRUE(s.ok());
    EXPECT_STREQ(s.c_str(), "hello");
  }
}

TEST_F(JsBackendConformanceTest, ObjectsArraysTypedArraysAndExceptions) {
  qps::JsCtx& c = js_ctx();

  qps::JsOwnedVal obj(c, qps::JsBackend::NewObject(c));
  qps::JsBackend::SetPropertyStr(c, obj.get(), "x",
                                 qps::JsBackend::NewInt32(c, 99));
  qps::JsOwnedVal got(c, qps::JsBackend::GetPropertyStr(c, obj.get(), "x"));
  int32_t x = 0;
  ASSERT_TRUE(qps::JsBackend::ToInt32(c, got.get(), x));
  EXPECT_EQ(x, 99);

  qps::JsOwnedVal arr(c, qps::JsBackend::NewArray(c));
  EXPECT_TRUE(qps::JsBackend::IsArray(c, arr.get()));
  qps::JsBackend::SetPropertyU32(c, arr.get(), 0,
                                 qps::JsBackend::NewFloat64(c, 3.5));
  qps::JsOwnedVal elem(c, qps::JsBackend::GetPropertyU32(c, arr.get(), 0));
  double v = 0.0;
  ASSERT_TRUE(qps::JsBackend::ToFloat64(c, elem.get(), v));
  EXPECT_DOUBLE_EQ(v, 3.5);

  qps::JsOwnedVal ta(c, qps::JsBackend::NewUint8cTypedArray(c, 16));
  EXPECT_FALSE(qps::JsBackend::IsException(ta.get()));
  qps::JsOwnedVal ta_len(c,
                         qps::JsBackend::GetPropertyStr(c, ta.get(), "length"));
  int32_t len = 0;
  ASSERT_TRUE(qps::JsBackend::ToInt32(c, ta_len.get(), len));
  EXPECT_EQ(len, 16);

  // Throw helpers return an exception sentinel and clear cleanly.
  EXPECT_TRUE(
      qps::JsBackend::IsException(qps::JsBackend::ThrowTypeError(c, "type")));
  JS_FreeValue(ctx_, JS_GetException(ctx_));

  EXPECT_TRUE(
      qps::JsBackend::IsException(qps::JsBackend::ThrowRangeError(c, "range")));
  JS_FreeValue(ctx_, JS_GetException(ctx_));

  EXPECT_TRUE(qps::JsBackend::IsException(
      qps::JsBackend::ThrowInternalError(c, "err: %s", "detail")));
  JS_FreeValue(ctx_, JS_GetException(ctx_));

  EXPECT_TRUE(qps::JsBackend::IsException(qps::JsBackend::ThrowOom(c)));
  JS_FreeValue(ctx_, JS_GetException(ctx_));
}

TEST_F(JsBackendConformanceTest, CanvasBackendAndRaiiGuards) {
  qps::OwnedCanvas owned_cvs;
  ASSERT_EQ(qps::Canvas::Create(8, 8, owned_cvs), qps::kOk);
  qps::OwnedContext owned_ctx;
  ASSERT_EQ(qps::Context::Create(owned_cvs.value(), owned_ctx), qps::kOk);

  auto& cvs_handle = *reinterpret_cast<qps::CanvasHandle*>(&owned_cvs.value());
  auto& c2d_handle =
      *reinterpret_cast<qps::Context2dHandle*>(&owned_ctx.value());

  const double segs[] = {2.0, 4.0};
  qps::CanvasBackend::SetLineDash(c2d_handle, segs, 2);

  qps::JsDashBuf dash;
  ASSERT_EQ(qps::CanvasBackend::GetLineDash(c2d_handle, dash), qps::kOk);
  ASSERT_EQ(dash.size(), 2U);
  EXPECT_DOUBLE_EQ(dash[0], 2.0);
  EXPECT_DOUBLE_EQ(dash[1], 4.0);

  qps::JsDashBuf other_dash;
  dash.swap(other_dash);
  EXPECT_FALSE(dash.ok());
  ASSERT_TRUE(other_dash.ok());
  other_dash.reset();
  EXPECT_FALSE(other_dash.ok());

  qps::JsDataUrl url;
  ASSERT_EQ(qps::CanvasBackend::ToDataUrl(cvs_handle, "image/png", url),
            qps::kOk);
  ASSERT_TRUE(url.ok());
  EXPECT_EQ(std::strncmp(url.c_str(), "data:image/png;base64,", 22), 0);

  qps::JsDataUrl other_url;
  url.swap(other_url);
  EXPECT_FALSE(url.ok());
  ASSERT_TRUE(other_url.ok());
  other_url.reset();
  EXPECT_FALSE(other_url.ok());
}

}  // namespace
