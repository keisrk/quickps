#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <string>
#include <vector>

#include "libquickps/quickps.h"

namespace {

class E2eTest : public ::testing::Test {
 protected:
  void SetUp() override { ASSERT_EQ(qps_.Init(), qps::kOk); }

  qps::QuickPs qps_;
};

constexpr const char* kSource = R"(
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
  qps::JsValGuard canvas(qps_.ctx());
  ASSERT_EQ(qps_.CreateCanvas(640, 480, canvas), qps::kOk);
  qps::Canvas* cvs = qps::JsGetCanvas(&qps_.ctx(), canvas.get());
  ASSERT_NE(cvs, nullptr);

  qps::JsValGuard scope(qps_.ctx());
  ASSERT_EQ(qps_.Setup(canvas, scope), qps::kOk);
  qps::JsValGuard code(qps_.ctx());
  ASSERT_EQ(qps_.Compile(kSource, code), qps::kOk);
  ASSERT_EQ(qps_.Execute(scope, code), qps::kOk);

  EXPECT_TRUE(qps::CanvasWrite(cvs, "output.png"));
}

TEST_F(E2eTest, ExportSvg) {
  qps::JsValGuard canvas(qps_.ctx());
  ASSERT_EQ(qps_.CreateCanvas(640, 480, canvas), qps::kOk);
  qps::JsValGuard scope(qps_.ctx());
  ASSERT_EQ(qps_.Setup(canvas, scope), qps::kOk);
  qps::JsValGuard code(qps_.ctx());
  ASSERT_EQ(qps_.Compile(kSource, code), qps::kOk);
  ASSERT_EQ(qps_.Execute(scope, code), qps::kOk);

  qps::OwnedBuf<char> svg_buf;
  ASSERT_EQ(qps_.ExportSvg(scope, svg_buf), qps::kOk);
  ASSERT_TRUE(svg_buf.ok());
  std::string svg(svg_buf.get());

  EXPECT_NE(svg.find("<svg"), std::string::npos);
  EXPECT_NE(svg.find("xmlns=\"http://www.w3.org/2000/svg\""),
            std::string::npos);
  EXPECT_NE(svg.find("</svg>"), std::string::npos);
  EXPECT_NE(svg.find("<path"), std::string::npos);
}

TEST_F(E2eTest, PointTextFillAndStroke) {
  constexpr const char* kTextSource = R"(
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

  qps::JsValGuard canvas(qps_.ctx());
  ASSERT_EQ(qps_.CreateCanvas(300, 150, canvas), qps::kOk);
  qps::Canvas* cvs = qps::JsGetCanvas(&qps_.ctx(), canvas.get());
  ASSERT_NE(cvs, nullptr);

  qps::JsValGuard scope(qps_.ctx());
  ASSERT_EQ(qps_.Setup(canvas, scope), qps::kOk);
  qps::JsValGuard code(qps_.ctx());
  ASSERT_EQ(qps_.Compile(kTextSource, code), qps::kOk);
  ASSERT_EQ(qps_.Execute(scope, code), qps::kOk);

  BLImageData data{};
  ASSERT_EQ(bl_image_get_data(qps::CanvasSurface(cvs), &data), BL_SUCCESS);
  const auto* pixels = static_cast<const uint32_t*>(data.pixel_data);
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
}

TEST_F(E2eTest, RasterCreationAndPixelManipulation) {
  constexpr const char* kRasterSource = R"(
    var raster = new Raster(new Size(20, 20));
    raster.position = new Point(10, 10);
    raster.setPixel(5, 5, new Color(1, 0, 0));
    var color = raster.getPixel(5, 5);
    if (Math.abs(color.red - 1) > 0.05 || Math.abs(color.green) > 0.05 || Math.abs(color.blue) > 0.05) {
      throw new Error('Pixel color mismatch: ' + color);
    }
  )";

  qps::JsValGuard canvas(qps_.ctx());
  ASSERT_EQ(qps_.CreateCanvas(100, 100, canvas), qps::kOk);
  qps::JsValGuard scope(qps_.ctx());
  ASSERT_EQ(qps_.Setup(canvas, scope), qps::kOk);
  qps::JsValGuard code(qps_.ctx());
  ASSERT_EQ(qps_.Compile(kRasterSource, code), qps::kOk);
  ASSERT_EQ(qps_.Execute(scope, code), qps::kOk);
}

TEST_F(E2eTest, RasterFromDataUrl) {
  constexpr const char* kRasterDataUrlSource = R"(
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

  qps::JsValGuard canvas(qps_.ctx());
  ASSERT_EQ(qps_.CreateCanvas(100, 100, canvas), qps::kOk);
  qps::JsValGuard scope(qps_.ctx());
  ASSERT_EQ(qps_.Setup(canvas, scope), qps::kOk);
  qps::JsValGuard code(qps_.ctx());
  ASSERT_EQ(qps_.Compile(kRasterDataUrlSource, code), qps::kOk);
  ASSERT_EQ(qps_.Execute(scope, code), qps::kOk);
}

std::filesystem::path FindSmileyPngPath() {
  if (const char* src_root = std::getenv("MESON_SOURCE_ROOT")) {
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
  for (const auto& p : candidates) {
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

  ASSERT_EQ(qps_.RegisterImage("smiley", smiley_path.c_str()), qps::kOk);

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

  qps::JsValGuard canvas(qps_.ctx());
  ASSERT_EQ(qps_.CreateCanvas(200, 200, canvas), qps::kOk);
  qps::JsValGuard scope(qps_.ctx());
  ASSERT_EQ(qps_.Setup(canvas, scope), qps::kOk);
  qps::JsValGuard code(qps_.ctx());
  ASSERT_EQ(qps_.Compile(source.c_str(), code), qps::kOk);
  qps::Status err = qps_.Execute(scope, code);
  if (err != qps::kOk) {
    qps_.DumpError(stderr);
    FAIL() << "QuickJS exception thrown: " << qps::StatusName(err);
  }
}

}  // namespace
