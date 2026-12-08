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
                      qps::RegisterCanvasClass(*ctx_));
    JS_SetPropertyStr(ctx_, global, "CanvasRenderingContext2D",
                      qps::RegisterContext2dClass(*ctx_));
    JS_SetPropertyStr(ctx_, global, "Image", qps::RegisterImageClass(*ctx_));
    JS_SetPropertyStr(ctx_, global, "createCanvas",
                      qps::NewCreateCanvasFn(*ctx_));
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
  qps::OwnedCanvas canvas;
  ASSERT_EQ(qps::Canvas::Create(600, 480, canvas), qps::kOk);
  qps::OwnedContext ctx;
  ASSERT_EQ(qps::Context::Create(canvas.value(), ctx), qps::kOk);
}

TEST_F(CanvasRenderingContext2dTest, ClipShim) {
  qps::OwnedCanvas owned_canvas;
  ASSERT_EQ(qps::Canvas::Create(100, 100, owned_canvas), qps::kOk);
  qps::Canvas& canvas = owned_canvas.value();
  qps::OwnedContext owned_ctx;
  ASSERT_EQ(qps::Context::Create(canvas, owned_ctx), qps::kOk);
  qps::Context& ctx = owned_ctx.value();

  ASSERT_TRUE(ctx.Save());
  ctx.BeginPath();
  ctx.MoveTo(50, 20);
  ctx.LineTo(80, 80);
  ctx.LineTo(20, 80);
  ctx.ClosePath();
  ctx.Clip(nullptr);

  qps::Color red = {1.0f, 0.0f, 0.0f, 1.0f};
  ctx.SetFillColor(red);
  ctx.FillRect(0, 0, 100, 100);
  ctx.Restore();

  BLImageData data{};
  ASSERT_EQ(bl_image_get_data(canvas.surface(), &data), BL_SUCCESS);
  const auto* pixels = static_cast<const uint32_t*>(data.pixel_data);
  const auto stride = data.stride / sizeof(uint32_t);

  EXPECT_EQ(pixels[50 * stride + 50], 0xFFFF0000U);
  EXPECT_EQ(pixels[10 * stride + 10], 0x00000000U);

  qps::Color green = {0.0f, 1.0f, 0.0f, 1.0f};
  ctx.SetFillColor(green);
  ctx.FillRect(0, 0, 20, 20);
  ASSERT_EQ(bl_image_get_data(canvas.surface(), &data), BL_SUCCESS);
  pixels = static_cast<const uint32_t*>(data.pixel_data);
  EXPECT_EQ(pixels[10 * stride + 10], 0xFF00FF00U);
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
    if (ctx.fillStyle !== '#000000' || ctx.strokeStyle !== '#000000')
      throw new Error('default styles mismatch');

    ctx.fillStyle = '#ff0000';
    if (ctx.fillStyle !== '#ff0000') throw new Error('fillStyle=' + ctx.fillStyle);
    ctx.fillStyle = 'not-a-color';
    if (ctx.fillStyle !== '#ff0000') throw new Error('invalid color overwrote fillStyle');

    ctx.globalAlpha = 0.5;
    if (Math.abs(ctx.globalAlpha - 0.5) > 1e-6) throw new Error('globalAlpha');
    ctx.globalAlpha = 2.0;
    if (Math.abs(ctx.globalAlpha - 0.5) > 1e-6) throw new Error('out-of-range globalAlpha not ignored');
    ctx.globalCompositeOperation = 'multiply';
    if (ctx.globalCompositeOperation !== 'multiply') throw new Error('compOp');

    var grad = ctx.createLinearGradient(0, 0, 100, 0);
    grad.addColorStop(0, 'red');
    grad.addColorStop(1, 'blue');
    ctx.fillStyle = grad;
    ctx.fillRect(0, 0, 100, 100);

    var rgrad = ctx.createRadialGradient(50, 50, 5, 50, 50, 40);
    rgrad.addColorStop(0, 'white');
    rgrad.addColorStop(1, 'black');
    ctx.fillStyle = rgrad;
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
    if (ctx.font !== '10px sans-serif') throw new Error('default font=' + ctx.font);
    if (ctx.textAlign !== 'start') throw new Error('default align');
    if (ctx.textBaseline !== 'alphabetic') throw new Error('default baseline');

    ctx.save();
    ctx.font = '24px ABeeZee';
    ctx.textAlign = 'center';
    ctx.textBaseline = 'middle';
    ctx.letterSpacing = '2px';
    ctx.font = 'not-a-valid-font';
    if (ctx.font !== '24px ABeeZee') throw new Error('invalid font overwrote state');

    var m24 = ctx.measureText('Hello');
    if (!(m24.width > 0)) throw new Error('measureText width <= 0');
    ctx.font = '48px ABeeZee';
    var m48 = ctx.measureText('Hello');
    if (!(m48.width > m24.width * 1.5)) throw new Error('measureText did not scale with size');

    ctx.restore();
    if (ctx.font !== '10px sans-serif') throw new Error('restore font failed');
    if (ctx.textAlign !== 'start') throw new Error('restore align failed');
    if (ctx.textBaseline !== 'alphabetic') throw new Error('restore baseline failed');

    ctx.font = '48px ABeeZee';
    ctx.textAlign = 'center';
    ctx.textBaseline = 'middle';
    ctx.fillStyle = '#ffffff';
    ctx.fillText('Hello', 100, 50);
    var filled = ctx.getImageData(0, 0, 200, 100).data;
    var white_count = 0;
    for (var i = 0; i < filled.length; i += 4) {
      if (filled[i] > 200 && filled[i + 1] > 200 && filled[i + 2] > 200) white_count++;
    }
    if (white_count < 20) throw new Error('fillText produced too few pixels: ' + white_count);

    ctx.clearRect(0, 0, 200, 100);
    ctx.strokeStyle = '#ff0000';
    ctx.lineWidth = 3;
    ctx.strokeText('Hello', 100, 50, 120);
    var stroked = ctx.getImageData(0, 0, 200, 100).data;
    var red_count = 0;
    for (var j = 0; j < stroked.length; j += 4) {
      if (stroked[j] > 200 && stroked[j + 1] < 30 && stroked[j + 2] < 30) red_count++;
    }
    if (red_count < 20) throw new Error('strokeText produced too few pixels: ' + red_count);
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
    c.width = 0;
    c.height = 0;
    if (c.width !== 0 || c.height !== 0) throw new Error('0x0 resize failed');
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
      throw new Error('ImageData opaque roundtrip mismatch');

    // Semi-transparent pixel premultiplication/unpremultiplication roundtrip.
    var semi = ctx.createImageData(4, 4);
    semi.data[0] = 0;
    semi.data[1] = 0;
    semi.data[2] = 255;
    semi.data[3] = 128;
    ctx.putImageData(semi, 0, 0);
    var semi_out = ctx.getImageData(0, 0, 4, 4);
    if (semi_out.data[0] !== 0 || semi_out.data[1] !== 0 ||
        Math.abs(semi_out.data[2] - 255) > 2 || semi_out.data[3] !== 128)
      throw new Error('ImageData semi-transparent roundtrip mismatch: ' +
                      semi_out.data[2] + ',' + semi_out.data[3]);
    true;
  )");
  ASSERT_FALSE(JS_IsException(r));
  EXPECT_TRUE(JS_ToBool(ctx_, r));
  JS_FreeValue(ctx_, r);
}

TEST_F(CanvasRenderingContext2dTest, ImageAndDrawImageAndToDataURL) {
  JSValue r = Eval(R"(
    var src = createCanvas(4, 4);
    var sctx = src.getContext('2d');
    sctx.fillStyle = '#00ff00';
    sctx.fillRect(0, 0, 4, 4);
    var url = src.toDataURL('image/png');
    if (url.indexOf('data:image/png;base64,') !== 0) throw new Error('bad data url');

    var img = new Image();
    img.src = url;
    if (img.naturalWidth !== 4 || img.naturalHeight !== 4) throw new Error('img decode failed');

    var dst = createCanvas(20, 20);
    var dctx = dst.getContext('2d');
    if (dctx.imageSmoothingEnabled !== true) throw new Error('default smoothing');
    dctx.imageSmoothingEnabled = false;
    if (dctx.imageSmoothingEnabled !== false) throw new Error('set smoothing failed');

    // 3-arg drawImage(img, dx, dy)
    dctx.drawImage(img, 2, 2);
    // 5-arg drawImage(img, dx, dy, dw, dh)
    dctx.drawImage(img, 10, 10, 6, 6);
    // 3-arg drawImage(canvas, dx, dy)
    dctx.drawImage(src, 15, 0);

    var p1 = dctx.getImageData(3, 3, 1, 1).data;
    if (p1[0] !== 0 || p1[1] !== 255 || p1[2] !== 0 || p1[3] !== 255)
      throw new Error('3-arg drawImage pixel mismatch');
    var p2 = dctx.getImageData(12, 12, 1, 1).data;
    if (p2[0] !== 0 || p2[1] !== 255 || p2[2] !== 0 || p2[3] !== 255)
      throw new Error('5-arg drawImage pixel mismatch');
    var p3 = dctx.getImageData(16, 1, 1, 1).data;
    if (p3[0] !== 0 || p3[1] !== 255 || p3[2] !== 0 || p3[3] !== 255)
      throw new Error('canvas drawImage pixel mismatch');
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
      "var blocked = new Image();\n"
      "blocked.src = '" +
      smiley_path.string() +
      "';\n"
      "if (blocked.naturalWidth !== 0 || blocked.naturalHeight !== 0) throw "
      "new Error('filesystem src must be blocked');\n"
      "var img = new Image();\n"
      "if (!img.load('" +
      smiley_path.string() +
      "')) throw new Error('load failed');\n"
      "if (img.naturalWidth !== 200 || img.naturalHeight !== 200) throw new "
      "Error('dims');\n"
      "var c = createCanvas(200, 200);\n"
      "var ctx = c.getContext('2d');\n"
      "ctx.drawImage(img, 0, 0);\n"
      "var outside = ctx.getImageData(10, 10, 1, 1).data;\n"
      "if (outside[3] !== 0) throw new Error('outside should be "
      "transparent');\n"
      "var center = ctx.getImageData(100, 100, 1, 1).data;\n"
      "if (center[0] < 200 || center[1] < 200 || center[2] > 80) throw new "
      "Error('center');\n"
      "var eye = ctx.getImageData(70, 65, 1, 1).data;\n"
      "if (eye[0] > 30 || eye[1] > 30 || eye[2] > 30 || eye[3] < 200) throw "
      "new Error('eye');\n"
      "true;\n";
  JSValue r = Eval(js.c_str());
  ASSERT_FALSE(JS_IsException(r));
  EXPECT_TRUE(JS_ToBool(ctx_, r));
  JS_FreeValue(ctx_, r);
}

TEST_F(CanvasRenderingContext2dTest, DirectCppTransformsCurvesAndRules) {
  qps::OwnedCanvas owned_canvas;
  ASSERT_EQ(qps::Canvas::Create(100, 100, owned_canvas), qps::kOk);
  qps::OwnedContext owned_ctx;
  ASSERT_EQ(qps::Context::Create(owned_canvas.value(), owned_ctx), qps::kOk);
  qps::Context& ctx = owned_ctx.value();

  EXPECT_FALSE(ctx.Arc(50, 50, -1.0, 0, 3.14, false));
  EXPECT_FALSE(ctx.ArcTo(10, 10, 20, 20, -5.0));

  ctx.SetTransform(1, 0, 0, 1, 10, 10);
  ctx.Translate(5, 5);
  ctx.Scale(2.0, 2.0);
  ctx.Rotate(0.0);
  ctx.Transform(1, 0, 0, 1, 0, 0);
  ctx.SetTransform(1, 0, 0, 1, 0, 0);

  // Concentric squares: center is inside under nonzero, outside under evenodd.
  ctx.BeginPath();
  ctx.Rect(10, 10, 80, 80);
  ctx.Rect(30, 30, 40, 40);
  EXPECT_TRUE(ctx.IsPointInPath(50, 50, "nonzero"));
  EXPECT_FALSE(ctx.IsPointInPath(50, 50, "evenodd"));

  ctx.BeginPath();
  ctx.MoveTo(0, 0);
  ctx.QuadraticCurveTo(25, 50, 50, 0);
  ctx.BezierCurveTo(60, 20, 80, 20, 90, 0);
  ctx.Stroke();

  qps::Color blue = {0.0f, 0.0f, 1.0f, 1.0f};
  ctx.SetFillColor(blue);
  ctx.FillRect(0, 0, 20, 20);
  ctx.ClearRect(5, 5, 10, 10);

  qps::PixelBuf px;
  ASSERT_EQ(ctx.GetImageData(10, 10, 1, 1, px), qps::kOk);
  ASSERT_EQ(px.size(), 4U);
  EXPECT_EQ(px[3], 0U);
}

}  // namespace
