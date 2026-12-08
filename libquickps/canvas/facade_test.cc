#include "libquickps/canvas/facade.h"

#include <gtest/gtest.h>
#include <quickjs.h>

#include <cstring>

namespace {

class CanvasFacadeTest : public ::testing::Test {
 protected:
  void SetUp() override {
    rt_ = JS_NewRuntime();
    ctx_ = JS_NewContext(rt_);
  }
  void TearDown() override {
    JS_FreeContext(ctx_);
    JS_FreeRuntime(rt_);
  }

  JSValue EvalGlobal(const char* code) {
    return JS_Eval(ctx_, code, std::strlen(code), "<facade_test>",
                   JS_EVAL_TYPE_GLOBAL);
  }

  JSRuntime* rt_ = nullptr;
  JSContext* ctx_ = nullptr;
};

TEST_F(CanvasFacadeTest, ClassRegistrationIsIdempotentAndOpaqueUnwrap) {
  JSValue c1 = qps::RegisterCanvasClass(*ctx_);
  JSValue c2 = qps::RegisterCanvasClass(*ctx_);
  EXPECT_TRUE(JS_IsConstructor(ctx_, c1));
  EXPECT_TRUE(JS_IsConstructor(ctx_, c2));

  JSValue ctx1 = qps::RegisterContext2dClass(*ctx_);
  JSValue ctx2 = qps::RegisterContext2dClass(*ctx_);
  EXPECT_TRUE(JS_IsConstructor(ctx_, ctx1));
  EXPECT_TRUE(JS_IsConstructor(ctx_, ctx2));

  JSValue img1 = qps::RegisterImageClass(*ctx_);
  JSValue img2 = qps::RegisterImageClass(*ctx_);
  EXPECT_TRUE(JS_IsConstructor(ctx_, img1));
  EXPECT_TRUE(JS_IsConstructor(ctx_, img2));

  JSValue global = JS_GetGlobalObject(ctx_);
  JS_SetPropertyStr(ctx_, global, "HTMLCanvasElement", c1);
  JS_SetPropertyStr(ctx_, global, "CanvasRenderingContext2D", ctx1);
  JS_SetPropertyStr(ctx_, global, "Image", img1);
  JS_SetPropertyStr(ctx_, global, "createCanvas",
                    qps::NewCreateCanvasFn(*ctx_));
  JS_FreeValue(ctx_, global);
  JS_FreeValue(ctx_, c2);
  JS_FreeValue(ctx_, ctx2);
  JS_FreeValue(ctx_, img2);

  JSValue cvs_val = EvalGlobal("createCanvas(32, 24)");
  ASSERT_FALSE(JS_IsException(cvs_val));
  qps::Canvas* cvs = qps::JsGetCanvas(*ctx_, cvs_val);
  ASSERT_NE(cvs, nullptr);
  EXPECT_EQ(cvs->width(), 32);
  EXPECT_EQ(cvs->height(), 24);
  EXPECT_EQ(qps::JsGetContext2d(*ctx_, cvs_val), nullptr);
  EXPECT_EQ(qps::JsGetImage(*ctx_, cvs_val), nullptr);

  JSValue img_val = EvalGlobal("new Image()");
  ASSERT_FALSE(JS_IsException(img_val));
  EXPECT_NE(qps::JsGetImage(*ctx_, img_val), nullptr);
  EXPECT_EQ(qps::JsGetCanvas(*ctx_, img_val), nullptr);

  JSValue c2d_val = EvalGlobal("createCanvas(10, 10).getContext('2d')");
  ASSERT_FALSE(JS_IsException(c2d_val));
  EXPECT_NE(qps::JsGetContext2d(*ctx_, c2d_val), nullptr);
  EXPECT_EQ(qps::JsGetCanvas(*ctx_, c2d_val), nullptr);

  // Primitives and null safely return nullptr.
  EXPECT_EQ(qps::JsGetCanvas(*ctx_, JS_NULL), nullptr);
  EXPECT_EQ(qps::JsGetContext2d(*ctx_, JS_UNDEFINED), nullptr);
  EXPECT_EQ(qps::JsGetImage(*ctx_, JS_NewInt32(ctx_, 7)), nullptr);

  JS_FreeValue(ctx_, c2d_val);
  JS_FreeValue(ctx_, img_val);
  JS_FreeValue(ctx_, cvs_val);
}

TEST_F(CanvasFacadeTest, RegisterCanvasModuleExports) {
  qps::RegisterCanvasModule(*ctx_);
  const char* mod_code = R"(
    import { Canvas, CanvasRenderingContext2D, Image, createCanvas } from 'canvas';
    globalThis.__mod_ok =
      typeof Canvas === 'function' &&
      typeof CanvasRenderingContext2D === 'function' &&
      typeof Image === 'function' &&
      typeof createCanvas === 'function' &&
      (createCanvas(8, 8) instanceof Canvas);
  )";
  JSValue r = JS_Eval(ctx_, mod_code, std::strlen(mod_code), "<mod_test>",
                      JS_EVAL_TYPE_MODULE);
  ASSERT_FALSE(JS_IsException(r));
  JS_FreeValue(ctx_, r);

  JSValue ok = EvalGlobal("globalThis.__mod_ok");
  ASSERT_FALSE(JS_IsException(ok));
  EXPECT_TRUE(JS_ToBool(ctx_, ok));
  JS_FreeValue(ctx_, ok);
}

TEST_F(CanvasFacadeTest, FacadeOpsErrorPaths) {
  JSValue global = JS_GetGlobalObject(ctx_);
  JS_SetPropertyStr(ctx_, global, "HTMLCanvasElement",
                    qps::RegisterCanvasClass(*ctx_));
  JS_SetPropertyStr(ctx_, global, "CanvasRenderingContext2D",
                    qps::RegisterContext2dClass(*ctx_));
  JS_SetPropertyStr(ctx_, global, "createCanvas",
                    qps::NewCreateCanvasFn(*ctx_));
  JS_FreeValue(ctx_, global);

  JSValue r = EvalGlobal(R"(
    var c = createCanvas(16, 16);
    var ctx = c.getContext('2d');

    // createImageData with 0 args or 0 dimension must throw.
    var threw_empty = false;
    try { ctx.createImageData(); } catch (e) { threw_empty = true; }
    if (!threw_empty) throw new Error('expected throw for 0 args');

    var threw_dim = false;
    try { ctx.createImageData(0, 10); } catch (e) { threw_dim = true; }
    if (!threw_dim) throw new Error('expected throw for 0 width');

    // Negative dimensions take abs() per HTML5 Canvas spec.
    var neg_img = ctx.createImageData(-4, -3);
    if (neg_img.width !== 4 || neg_img.height !== 3 || neg_img.data.length !== 48)
      throw new Error('negative createImageData abs() mismatch');

    // setLineDash non-array must throw TypeError.
    var threw_dash = false;
    try { ctx.setLineDash('not-an-array'); } catch (e) { threw_dash = true; }
    if (!threw_dash) throw new Error('expected throw for non-array dash');

    // arc with negative radius must throw.
    var threw_arc = false;
    try { ctx.arc(0, 0, -1, 0, 1); } catch (e) { threw_arc = true; }
    if (!threw_arc) throw new Error('expected throw for negative arc radius');

    true;
  )");
  ASSERT_FALSE(JS_IsException(r));
  EXPECT_TRUE(JS_ToBool(ctx_, r));
  JS_FreeValue(ctx_, r);
}

}  // namespace
