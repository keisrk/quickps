#include "libquickps/canvas/context.h"

#include <gtest/gtest.h>
#include <quickjs.h>

#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <string>

#include "libquickps/canvas/facade.h"
#include "libquickps/canvas/image.h"

namespace {

class CanvasRenderingContext2dTest : public ::testing::Test {
 protected:
  void SetUp() override {
    rt_ = JS_NewRuntime();
    ctx_ = JS_NewContext(rt_);
    JSValue global = JS_GetGlobalObject(ctx_);
    JS_SetPropertyStr(ctx_, global, "HTMLCanvasElement",
                      qps_register_canvas_class(ctx_));
    JS_SetPropertyStr(ctx_, global, "CanvasRenderingContext2D",
                      qps_register_context2d_class(ctx_));
    JS_SetPropertyStr(ctx_, global, "Image", qps_register_image_class(ctx_));
    JS_SetPropertyStr(ctx_, global, "createCanvas",
                      qps_new_create_canvas_fn(ctx_));
    JS_FreeValue(ctx_, global);
  }
  void TearDown() override {
    JS_FreeContext(ctx_);
    JS_FreeRuntime(rt_);
  }

  JSValue Eval(const char* code) {
    JSValue val =
        JS_Eval(ctx_, code, std::strlen(code), "<test>", JS_EVAL_TYPE_GLOBAL);
    return val;
  }

  JSRuntime* rt_ = nullptr;
  JSContext* ctx_ = nullptr;
};

TEST_F(CanvasRenderingContext2dTest, Blend2dApi) {
  qps_canvas_t* canvas = qps_canvas_create(600, 480);
  ASSERT_NE(canvas, nullptr);
  qps_context_t* ctx = qps_context_create(canvas);
  ASSERT_NE(ctx, nullptr);
  qps_context_destroy(ctx);
  qps_canvas_destroy(canvas);
}

TEST_F(CanvasRenderingContext2dTest, ClipShim) {
  qps_canvas_t* canvas = qps_canvas_create(100, 100);
  ASSERT_NE(canvas, nullptr);
  qps_context_t* ctx = qps_context_create(canvas);
  ASSERT_NE(ctx, nullptr);

  ASSERT_TRUE(qps_context_save(ctx));
  qps_context_begin_path(ctx);
  qps_context_move_to(ctx, 50, 20);
  qps_context_line_to(ctx, 80, 80);
  qps_context_line_to(ctx, 20, 80);
  qps_context_close_path(ctx);
  qps_context_clip(ctx, nullptr);

  qps_color_t red = {1.0f, 0.0f, 0.0f, 1.0f};
  qps_context_set_fill_color(ctx, red);
  qps_context_fill_rect(ctx, 0, 0, 100, 100);
  qps_context_restore(ctx);

  BLImageData data{};
  ASSERT_EQ(bl_image_get_data(qps_canvas_surface(canvas), &data), BL_SUCCESS);
  const auto* pixels = static_cast<const uint32_t*>(data.pixel_data);
  const auto stride = data.stride / sizeof(uint32_t);

  EXPECT_EQ(pixels[50 * stride + 50], 0xFFFF0000U);
  EXPECT_EQ(pixels[10 * stride + 10], 0x00000000U);

  qps_color_t green = {0.0f, 1.0f, 0.0f, 1.0f};
  qps_context_set_fill_color(ctx, green);
  qps_context_fill_rect(ctx, 0, 0, 20, 20);
  ASSERT_EQ(bl_image_get_data(qps_canvas_surface(canvas), &data), BL_SUCCESS);
  pixels = static_cast<const uint32_t*>(data.pixel_data);
  EXPECT_EQ(pixels[10 * stride + 10], 0xFF00FF00U);

  qps_context_destroy(ctx);
  qps_canvas_destroy(canvas);
}

TEST_F(CanvasRenderingContext2dTest, CreateCanvasAndGetContextJSInterop) {
  JSValue r = Eval(R"(
    var c = createCanvas(640, 480, 'image');
    if (!(c instanceof HTMLCanvasElement)) throw new Error('not canvas');
    var ctx = c.getContext('2d');
    if (!(ctx instanceof CanvasRenderingContext2D)) throw new Error('not c2d');
    if (c.getContext('2d') !== ctx) throw new Error('not cached');
    if (ctx.canvas !== c) throw new Error('canvas back-ref mismatch');
    ctx.save();
    ctx.restore();
    true;
  )");
  ASSERT_FALSE(JS_IsException(r));
  EXPECT_TRUE(JS_ToBool(ctx_, r));
  JS_FreeValue(ctx_, r);
}

TEST_F(CanvasRenderingContext2dTest, PathAndGeometryJSInterop) {
  JSValue r = Eval(R"(
    var c = createCanvas(100, 100);
    var ctx = c.getContext('2d');
    ctx.beginPath();
    ctx.rect(10, 10, 50, 50);
    if (!ctx.isPointInPath(25, 25)) throw new Error('point should be inside');
    if (ctx.isPointInPath(5, 5)) throw new Error('point should be outside');
    ctx.beginPath();
    ctx.moveTo(0, 0);
    ctx.arcTo(50, 0, 50, 50, 10);
    ctx.arc(50, 50, 20, 0, Math.PI * 2, false);
    ctx.fill();
    true;
  )");
  ASSERT_FALSE(JS_IsException(r));
  EXPECT_TRUE(JS_ToBool(ctx_, r));
  JS_FreeValue(ctx_, r);
}

TEST_F(CanvasRenderingContext2dTest, StrokeAndLineDashJSInterop) {
  JSValue r = Eval(R"(
    var c = createCanvas(100, 100);
    var ctx = c.getContext('2d');
    ctx.lineWidth = 4;
    ctx.lineCap = 'round';
    ctx.lineJoin = 'bevel';
    ctx.miterLimit = 8;
    ctx.lineDashOffset = 2.5;
    ctx.setLineDash([5, 3, 2]);
    var d = ctx.getLineDash();
    if (ctx.lineWidth !== 4 || ctx.lineCap !== 'round' || ctx.lineJoin !== 'bevel')
      throw new Error('stroke props mismatch');
    if (ctx.miterLimit !== 8 || ctx.lineDashOffset !== 2.5)
      throw new Error('miter/dashOffset mismatch');
    if (d.length !== 6 || d[0] !== 5 || d[3] !== 5)
      throw new Error('odd dash duplication failed');
    true;
  )");
  ASSERT_FALSE(JS_IsException(r));
  EXPECT_TRUE(JS_ToBool(ctx_, r));
  JS_FreeValue(ctx_, r);
}

TEST_F(CanvasRenderingContext2dTest, StylesAndCompositingJSInterop) {
  JSValue r = Eval(R"(
    var c = createCanvas(100, 100);
    var ctx = c.getContext('2d');
    ctx.fillStyle = '#ff0000';
    if (ctx.fillStyle !== '#ff0000') throw new Error('fillStyle=' + ctx.fillStyle);
    ctx.globalAlpha = 0.5;
    if (Math.abs(ctx.globalAlpha - 0.5) > 1e-6) throw new Error('globalAlpha');
    ctx.globalCompositeOperation = 'multiply';
    if (ctx.globalCompositeOperation !== 'multiply') throw new Error('compOp');

    var grad = ctx.createLinearGradient(0, 0, 100, 0);
    grad.addColorStop(0, 'red');
    grad.addColorStop(1, 'blue');
    ctx.fillStyle = grad;
    ctx.fillRect(0, 0, 100, 100);

    var pat = ctx.createPattern(createCanvas(4, 4), 'repeat');
    ctx.strokeStyle = pat;
    ctx.strokeRect(5, 5, 20, 20);
    true;
  )");
  ASSERT_FALSE(JS_IsException(r));
  EXPECT_TRUE(JS_ToBool(ctx_, r));
  JS_FreeValue(ctx_, r);
}

TEST_F(CanvasRenderingContext2dTest, FontStateMeasureFillAndStrokeText) {
  JSValue r = Eval(R"(
    var c = createCanvas(200, 100);
    var ctx = c.getContext('2d');
    ctx.font = '24px ABeeZee';
    ctx.textAlign = 'center';
    ctx.textBaseline = 'middle';
    ctx.letterSpacing = '2px';
    var m = ctx.measureText('Hello');
    if (!(m.width > 0)) throw new Error('measureText width <= 0');
    ctx.fillStyle = '#ffffff';
    ctx.fillText('Hello', 100, 50);
    ctx.strokeStyle = '#ff0000';
    ctx.strokeText('Hello', 100, 50, 80);
    true;
  )");
  ASSERT_FALSE(JS_IsException(r));
  EXPECT_TRUE(JS_ToBool(ctx_, r));
  JS_FreeValue(ctx_, r);
}

TEST_F(CanvasRenderingContext2dTest, CanvasResizing) {
  JSValue r = Eval(R"(
    var c = createCanvas(50, 50);
    var ctx = c.getContext('2d');
    ctx.fillStyle = '#ff0000';
    ctx.fillRect(0, 0, 50, 50);
    c.width = 80;
    c.height = 60;
    if (c.width !== 80 || c.height !== 60) throw new Error('resize failed');
    var d = ctx.getImageData(10, 10, 1, 1);
    if (d.data[3] !== 0) throw new Error('canvas not cleared after resize');
    true;
  )");
  ASSERT_FALSE(JS_IsException(r));
  EXPECT_TRUE(JS_ToBool(ctx_, r));
  JS_FreeValue(ctx_, r);
}

TEST_F(CanvasRenderingContext2dTest, ImageDataManipulation) {
  JSValue r = Eval(R"(
    var c = createCanvas(20, 20);
    var ctx = c.getContext('2d');
    var imgData = ctx.createImageData(4, 4);
    for (var i = 0; i < imgData.data.length; i += 4) {
      imgData.data[i] = 255;
      imgData.data[i + 1] = 128;
      imgData.data[i + 2] = 0;
      imgData.data[i + 3] = 255;
    }
    ctx.putImageData(imgData, 5, 5);
    var out = ctx.getImageData(6, 6, 1, 1);
    if (out.data[0] !== 255 || out.data[1] !== 128 || out.data[2] !== 0 || out.data[3] !== 255)
      throw new Error('ImageData roundtrip mismatch');
    true;
  )");
  ASSERT_FALSE(JS_IsException(r));
  EXPECT_TRUE(JS_ToBool(ctx_, r));
  JS_FreeValue(ctx_, r);
}

TEST_F(CanvasRenderingContext2dTest, ImageAndDrawImageAndToDataURL) {
  JSValue r = Eval(R"(
    var src = createCanvas(8, 8);
    var sctx = src.getContext('2d');
    sctx.fillStyle = '#00ff00';
    sctx.fillRect(0, 0, 8, 8);
    var url = src.toDataURL('image/png');
    if (url.indexOf('data:image/png;base64,') !== 0) throw new Error('bad data url');

    var img = new Image();
    img.src = url;
    if (img.naturalWidth !== 8 || img.naturalHeight !== 8) throw new Error('img decode failed');

    var dst = createCanvas(16, 16);
    var dctx = dst.getContext('2d');
    dctx.drawImage(img, 2, 2);
    var px = dctx.getImageData(4, 4, 1, 1).data;
    if (px[0] !== 0 || px[1] !== 255 || px[2] !== 0 || px[3] !== 255)
      throw new Error('drawImage pixel mismatch');
    true;
  )");
  ASSERT_FALSE(JS_IsException(r));
  EXPECT_TRUE(JS_ToBool(ctx_, r));
  JS_FreeValue(ctx_, r);
}

TEST_F(CanvasRenderingContext2dTest, SmileyImageFileLoadAndDraw) {
  std::filesystem::path smiley_path("examples/smiley.png");
  if (!std::filesystem::exists(smiley_path)) {
    if (const char* src_root = std::getenv("MESON_SOURCE_ROOT")) {
      smiley_path = std::filesystem::path(src_root) / "examples" / "smiley.png";
    } else {
      smiley_path = "../../examples/smiley.png";
    }
  }
  ASSERT_TRUE(std::filesystem::exists(smiley_path));

  std::string js =
      "var img = new Image();\n"
      "if (!img.load('" +
      smiley_path.string() +
      "')) throw new Error('load failed');\n"
      "if (img.naturalWidth !== 200 || img.naturalHeight !== 200) throw new "
      "Error('dims');\n"
      "var c = createCanvas(200, 200);\n"
      "var ctx = c.getContext('2d');\n"
      "ctx.drawImage(img, 0, 0);\n"
      "var center = ctx.getImageData(100, 100, 1, 1).data;\n"
      "if (center[0] < 200 || center[1] < 200 || center[2] > 80) throw new "
      "Error('center');\n"
      "true;\n";
  JSValue r = Eval(js.c_str());
  ASSERT_FALSE(JS_IsException(r));
  EXPECT_TRUE(JS_ToBool(ctx_, r));
  JS_FreeValue(ctx_, r);
}

}  // namespace
