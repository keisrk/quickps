#include "libquickps/quickps.h"

#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>

namespace {

class QuickPsTest : public ::testing::Test {
 protected:
  void SetUp() override { ASSERT_EQ(qps_.Init(), qps::kOk); }

  qps::QuickPs qps_;
};

TEST_F(QuickPsTest, Init) {
  qps::JsValGuard canvas(qps_.ctx());
  ASSERT_EQ(qps_.CreateCanvas(640, 480, canvas), qps::kOk);

  JSContext& ctx = qps_.ctx();
  qps::JsValGuard global(ctx, JS_GetGlobalObject(&ctx));
  qps::JsValGuard self(ctx, JS_GetPropertyStr(&ctx, global.get(), "self"));
  qps::JsValGuard window(ctx, JS_GetPropertyStr(&ctx, self.get(), "window"));
  qps::JsValGuard ctor(
      ctx, JS_GetPropertyStr(&ctx, window.get(), "HTMLCanvasElement"));
  EXPECT_TRUE(JS_IsInstanceOf(&ctx, canvas.get(), ctor.get()));

  qps::JsValGuard scope(qps_.ctx());
  ASSERT_EQ(qps_.Setup(canvas, scope), qps::kOk);
}

struct DrawnState {
  int width = 0;
  int height = 0;
};

void OnDrawRecord(qps::Canvas& cvs, void* ud) {
  auto* st = static_cast<DrawnState*>(ud);
  st->width = cvs.width();
  st->height = cvs.height();
}

TEST_F(QuickPsTest, DefineScope) {
  DrawnState state;
  qps::ScopeConfig cfg;
  cfg.width = 800;
  cfg.height = 600;
  cfg.on_draw = OnDrawRecord;
  cfg.on_draw_user_data = &state;

  qps::JsValGuard canvas(qps_.ctx());
  ASSERT_EQ(qps_.DefineScope(cfg, canvas), qps::kOk);

  qps::JsValGuard scope(qps_.ctx());
  ASSERT_EQ(qps_.Setup(canvas, scope), qps::kOk);

  qps::JsValGuard code(qps_.ctx());
  ASSERT_EQ(qps_.Compile(
                "var p = new Path.Circle([100, 100], 50); p.fillColor = 'red';",
                code),
            qps::kOk);
  ASSERT_EQ(qps_.Execute(scope, code), qps::kOk);
  EXPECT_EQ(state.width, 800);
  EXPECT_EQ(state.height, 600);
}

TEST_F(QuickPsTest, RegisterImageAndResolveViaRaster) {
  std::filesystem::path smiley_path("examples/smiley.png");
  if (!std::filesystem::exists(smiley_path)) {
    if (const char* src_root = std::getenv("MESON_SOURCE_ROOT")) {
      smiley_path = std::filesystem::path(src_root) / "examples" / "smiley.png";
    } else {
      smiley_path = "../../examples/smiley.png";
    }
  }
  ASSERT_TRUE(std::filesystem::exists(smiley_path));

  ASSERT_EQ(qps_.RegisterImage("smiley", smiley_path.c_str()), qps::kOk);

  qps::JsValGuard canvas(qps_.ctx());
  ASSERT_EQ(qps_.CreateCanvas(400, 400, canvas), qps::kOk);
  qps::JsValGuard scope(qps_.ctx());
  ASSERT_EQ(qps_.Setup(canvas, scope), qps::kOk);

  constexpr const char* kScript = R"(
    var img = document.getElementById('smiley');
    if (!img || img.naturalWidth !== 200 || img.naturalHeight !== 200) {
      throw new Error('document.getElementById failed or dimensions mismatch');
    }
    var r1 = new Raster('smiley');
    if (r1.width !== 200 || r1.height !== 200) {
      throw new Error('Raster by id failed: ' + r1.width + 'x' + r1.height);
    }
    var r2 = new Raster(img);
    if (r2.width !== 200 || r2.height !== 200) {
      throw new Error('Raster by element failed: ' + r2.width + 'x' + r2.height);
    }
  )";

  qps::JsValGuard code(qps_.ctx());
  ASSERT_EQ(qps_.Compile(kScript, code), qps::kOk);
  qps::Status err = qps_.Execute(scope, code);
  if (err != qps::kOk) {
    qps_.DumpError(stderr);
    FAIL() << "QuickJS exception thrown: " << qps::StatusName(err);
  }
}

TEST_F(QuickPsTest, ErrorPathsAndSvgTextRaii) {
  EXPECT_EQ(qps_.RegisterImage("missing", "/nonexistent/path/to/image.png"),
            qps::kCanvasErrImageLoad);

  qps::JsValGuard bad_code(qps_.ctx());
  EXPECT_EQ(qps_.Compile("function ( {", bad_code), qps::kJsErrCompile);

  qps::JsValGuard canvas(qps_.ctx());
  ASSERT_EQ(qps_.CreateCanvas(100, 100, canvas), qps::kOk);
  qps::JsValGuard scope(qps_.ctx());
  ASSERT_EQ(qps_.Setup(canvas, scope), qps::kOk);

  qps::JsValGuard throw_code(qps_.ctx());
  ASSERT_EQ(qps_.Compile("throw new Error('boom');", throw_code), qps::kOk);
  EXPECT_EQ(qps_.Execute(scope, throw_code), qps::kJsErrExecute);

  qps::SvgText svg;
  EXPECT_FALSE(svg.ok());
  EXPECT_EQ(svg.c_str(), nullptr);
  ASSERT_EQ(qps_.ExportSvg(scope, svg), qps::kOk);
  ASSERT_TRUE(svg.ok());
  EXPECT_NE(std::string(svg.c_str()).find("<svg"), std::string::npos);

  qps::SvgText other;
  svg.swap(other);
  EXPECT_FALSE(svg.ok());
  EXPECT_TRUE(other.ok());
  other.reset();
  EXPECT_FALSE(other.ok());
}

}  // namespace
