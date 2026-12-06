#include <gtest/gtest.h>
#include <libquickps/quickps.h>

#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

namespace {

class E2eTest : public ::testing::Test {
 protected:
  void SetUp() override { ASSERT_EQ(qps_init(&qps_), QPS_OK); }
  void TearDown() override { qps_terminate(&qps_); }

  qps_t qps_{};
};

const char *kSource = R"(
    var style = {
        fillColor: new Color(74, 21, 173),
        strokeColor: new Color(74, 21, 173),
        strokeWidth: 1.5
    };

    var first = new Path.Rectangle([50, 50], [250, 250]);
    first.style = style;

    var path = new Path();
    path.strokeColor = new Color(74, 21, 173);
    var start = new Point(100, 100);
    path.moveTo(start);
    path.lineTo(start + [ 100, -50 ]);
)";

TEST_F(E2eTest, AllTheWay) {
  JSValue canvas = JS_UNDEFINED;
  ASSERT_EQ(qps_create_canvas(&qps_, 640, 480, &canvas), QPS_OK);
  qps_canvas_t *cvs = qps_js_get_canvas(qps_.ctx, canvas);
  ASSERT_NE(cvs, nullptr);

  JSValue scope = JS_UNDEFINED;
  ASSERT_EQ(qps_setup(&qps_, canvas, &scope), QPS_OK);
  JSValue code = JS_UNDEFINED;
  ASSERT_EQ(qps_compile(&qps_, kSource, &code), QPS_OK);
  ASSERT_EQ(qps_execute(&qps_, scope, code), QPS_OK);

  EXPECT_TRUE(qps_canvas_write(cvs, "output.png"));

  JS_FreeValue(qps_.ctx, code);
  JS_FreeValue(qps_.ctx, scope);
}

TEST_F(E2eTest, ExportSvg) {
  JSValue canvas = JS_UNDEFINED;
  ASSERT_EQ(qps_create_canvas(&qps_, 640, 480, &canvas), QPS_OK);
  JSValue scope = JS_UNDEFINED;
  ASSERT_EQ(qps_setup(&qps_, canvas, &scope), QPS_OK);
  JSValue code = JS_UNDEFINED;
  ASSERT_EQ(qps_compile(&qps_, kSource, &code), QPS_OK);
  ASSERT_EQ(qps_execute(&qps_, scope, code), QPS_OK);

  char *svg_cstr = nullptr;
  ASSERT_EQ(qps_export_svg(&qps_, scope, &svg_cstr), QPS_OK);
  std::string svg(svg_cstr);
  free(svg_cstr);

  EXPECT_NE(svg.find("<svg"), std::string::npos);
  EXPECT_NE(svg.find("xmlns=\"http://www.w3.org/2000/svg\""),
            std::string::npos);
  EXPECT_NE(svg.find("</svg>"), std::string::npos);
  EXPECT_NE(svg.find("<path"), std::string::npos);

  JS_FreeValue(qps_.ctx, code);
  JS_FreeValue(qps_.ctx, scope);
}

TEST_F(E2eTest, PointTextFillAndStroke) {
  const char *kTextSource = R"(
    var text = new PointText({
        point: [30, 100],
        content: 'QuickPS',
        fontFamily: 'ABeeZee',
        fontWeight: 'bold',
        fontSize: 48,
        fillColor: '#ffffff',
        strokeColor: '#ff0000',
        strokeWidth: 4,
        strokeJoin: 'round',
        paintOrder: 'stroke'
    });
  )";

  JSValue canvas = JS_UNDEFINED;
  ASSERT_EQ(qps_create_canvas(&qps_, 300, 150, &canvas), QPS_OK);
  qps_canvas_t *cvs = qps_js_get_canvas(qps_.ctx, canvas);
  ASSERT_NE(cvs, nullptr);

  JSValue scope = JS_UNDEFINED;
  ASSERT_EQ(qps_setup(&qps_, canvas, &scope), QPS_OK);
  JSValue code = JS_UNDEFINED;
  ASSERT_EQ(qps_compile(&qps_, kTextSource, &code), QPS_OK);
  ASSERT_EQ(qps_execute(&qps_, scope, code), QPS_OK);

  BLImageData data{};
  ASSERT_EQ(bl_image_get_data(qps_canvas_surface(cvs), &data), BL_SUCCESS);
  const auto *pixels = static_cast<const uint32_t *>(data.pixel_data);
  const auto stride = data.stride / sizeof(uint32_t);

  size_t red_stroke_pixels = 0;
  size_t white_fill_pixels = 0;
  for (int y = 0; y < 150; ++y) {
    for (int x = 0; x < 300; ++x) {
      uint32_t px = pixels[y * stride + x];
      uint32_t r = (px >> 16) & 0xFFU;
      uint32_t g = (px >> 8) & 0xFFU;
      uint32_t b = px & 0xFFU;
      if (r > 200 && g < 30 && b < 30) {
        ++red_stroke_pixels;
      } else if (r > 200 && g > 200 && b > 200) {
        ++white_fill_pixels;
      }
    }
  }
  EXPECT_GT(red_stroke_pixels, 50U);
  EXPECT_GT(white_fill_pixels, 50U);

  JS_FreeValue(qps_.ctx, code);
  JS_FreeValue(qps_.ctx, scope);
}

TEST_F(E2eTest, RasterCreationAndPixelManipulation) {
  const char *kRasterSource = R"(
    var raster = new Raster(new Size(20, 20));
    raster.position = new Point(10, 10);
    raster.setPixel(5, 5, new Color(1, 0, 0));
    var color = raster.getPixel(5, 5);
    if (Math.abs(color.red - 1) > 0.05 || Math.abs(color.green) > 0.05 || Math.abs(color.blue) > 0.05) {
      throw new Error('Pixel color mismatch: ' + color);
    }
  )";

  JSValue canvas = JS_UNDEFINED;
  ASSERT_EQ(qps_create_canvas(&qps_, 100, 100, &canvas), QPS_OK);
  JSValue scope = JS_UNDEFINED;
  ASSERT_EQ(qps_setup(&qps_, canvas, &scope), QPS_OK);
  JSValue code = JS_UNDEFINED;
  ASSERT_EQ(qps_compile(&qps_, kRasterSource, &code), QPS_OK);
  ASSERT_EQ(qps_execute(&qps_, scope, code), QPS_OK);

  JS_FreeValue(qps_.ctx, code);
  JS_FreeValue(qps_.ctx, scope);
}

TEST_F(E2eTest, RasterFromDataUrl) {
  const char *kRasterDataUrlSource = R"(
    var c = createCanvas(4, 4);
    var ctx = c.getContext('2d');
    ctx.fillStyle = '#00ff00';
    ctx.fillRect(0, 0, 4, 4);
    var dataUrl = c.toDataURL('image/png');

    var raster = new Raster(dataUrl);
    raster.position = new Point(20, 20);
    var color = raster.getPixel(2, 2);
    if (Math.abs(color.green - 1) > 0.05) {
      throw new Error('Raster data URL pixel mismatch: ' + color);
    }
  )";

  JSValue canvas = JS_UNDEFINED;
  ASSERT_EQ(qps_create_canvas(&qps_, 100, 100, &canvas), QPS_OK);
  JSValue scope = JS_UNDEFINED;
  ASSERT_EQ(qps_setup(&qps_, canvas, &scope), QPS_OK);
  JSValue code = JS_UNDEFINED;
  ASSERT_EQ(qps_compile(&qps_, kRasterDataUrlSource, &code), QPS_OK);
  ASSERT_EQ(qps_execute(&qps_, scope, code), QPS_OK);

  JS_FreeValue(qps_.ctx, code);
  JS_FreeValue(qps_.ctx, scope);
}

static std::filesystem::path FindSmileyPngPath() {
  if (const char *src_root = std::getenv("MESON_SOURCE_ROOT")) {
    auto p = std::filesystem::path(src_root) / "examples" / "smiley.png";
    if (std::filesystem::exists(p)) {
      return std::filesystem::canonical(p);
    }
  }
  const std::vector<std::filesystem::path> candidates = {
      "../../examples/smiley.png",
      "examples/smiley.png",
      "../examples/smiley.png",
  };
  for (const auto &p : candidates) {
    if (std::filesystem::exists(p)) {
      return std::filesystem::canonical(p);
    }
  }
  return "examples/smiley.png";
}

TEST_F(E2eTest, RasterFromSmileyPngFile) {
  auto smiley_path = FindSmileyPngPath();
  ASSERT_TRUE(std::filesystem::exists(smiley_path));

  std::string disallowed_source =
      "var unauth = new Raster('" + smiley_path.string() +
      "');\n"
      "if (unauth.size.width !== 0 || unauth.size.height !== 0) {\n"
      "  throw new Error('Direct filesystem read should be disallowed');\n"
      "}\n";

  ASSERT_EQ(qps_register_image(&qps_, "smiley", smiley_path.c_str()), QPS_OK);

  std::string source =
      disallowed_source +
      "var raster = new Raster('smiley');\n"
      "raster.position = new Point(100, 100);\n"
      "var size = raster.size;\n"
      "if (size.width !== 200 || size.height !== 200) {\n"
      "  throw new Error('Unexpected size: ' + size);\n"
      "}\n"
      "var center = raster.getPixel(100, 100);\n"
      "if (center.red < 0.8 || center.green < 0.8 || center.blue > 0.3) {\n"
      "  throw new Error('Center color mismatch: ' + center);\n"
      "}\n"
      "var eye = raster.getPixel(70, 65);\n"
      "if (eye.red > 0.1 || eye.green > 0.1 || eye.blue > 0.1) {\n"
      "  throw new Error('Eye color mismatch: ' + eye);\n"
      "}\n";

  JSValue canvas = JS_UNDEFINED;
  ASSERT_EQ(qps_create_canvas(&qps_, 200, 200, &canvas), QPS_OK);
  JSValue scope = JS_UNDEFINED;
  ASSERT_EQ(qps_setup(&qps_, canvas, &scope), QPS_OK);
  JSValue code = JS_UNDEFINED;
  ASSERT_EQ(qps_compile(&qps_, source.c_str(), &code), QPS_OK);
  if (qps_execute(&qps_, scope, code) != QPS_OK) {
    qps_dump_error(qps_.ctx, stderr);
    FAIL() << "QuickJS exception thrown";
  }

  JS_FreeValue(qps_.ctx, code);
  JS_FreeValue(qps_.ctx, scope);
}

}  // namespace
