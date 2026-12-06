#include "libquickps/quickps.h"

#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>

namespace {

class QuickPsTest : public ::testing::Test {
 protected:
  void SetUp() override { ASSERT_EQ(qps_.init(), qps::kOk); }

  qps::QuickPs qps_;
};

TEST_F(QuickPsTest, Init) {
  qps::JsValGuard canvas(qps_.ctx());
  ASSERT_EQ(qps_.create_canvas(640, 480, canvas), qps::kOk);

  JSContext& ctx = qps_.ctx();
  qps::JsValGuard global(ctx, JS_GetGlobalObject(&ctx));
  qps::JsValGuard self(ctx, JS_GetPropertyStr(&ctx, global.get(), "self"));
  qps::JsValGuard window(ctx, JS_GetPropertyStr(&ctx, self.get(), "window"));
  qps::JsValGuard ctor(
      ctx, JS_GetPropertyStr(&ctx, window.get(), "HTMLCanvasElement"));
  EXPECT_TRUE(JS_IsInstanceOf(&ctx, canvas.get(), ctor.get()));

  qps::JsValGuard scope(qps_.ctx());
  ASSERT_EQ(qps_.setup(canvas, scope), qps::kOk);
}

struct DrawnState {
  int width = 0;
  int height = 0;
};

static void OnDrawRecord(qps_canvas_t* cvs, void* ud) {
  auto* st = static_cast<DrawnState*>(ud);
  st->width = qps_canvas_width(cvs);
  st->height = qps_canvas_height(cvs);
}

TEST_F(QuickPsTest, DefineScope) {
  DrawnState state;
  qps::ScopeConfig cfg;
  cfg.width = 800;
  cfg.height = 600;
  cfg.on_draw = OnDrawRecord;
  cfg.on_draw_user_data = &state;

  qps::JsValGuard canvas(qps_.ctx());
  ASSERT_EQ(qps_.define_scope(cfg, canvas), qps::kOk);

  qps::JsValGuard scope(qps_.ctx());
  ASSERT_EQ(qps_.setup(canvas, scope), qps::kOk);

  qps::JsValGuard code(qps_.ctx());
  ASSERT_EQ(qps_.compile(
                "var p = new Path.Circle([100, 100], 50); p.fillColor = 'red';",
                code),
            qps::kOk);
  ASSERT_EQ(qps_.execute(scope, code), qps::kOk);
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

  ASSERT_EQ(qps_.register_image("smiley", smiley_path.c_str()), qps::kOk);

  qps::JsValGuard canvas(qps_.ctx());
  ASSERT_EQ(qps_.create_canvas(400, 400, canvas), qps::kOk);
  qps::JsValGuard scope(qps_.ctx());
  ASSERT_EQ(qps_.setup(canvas, scope), qps::kOk);

  const char* kScript = R"(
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
  ASSERT_EQ(qps_.compile(kScript, code), qps::kOk);
  qps::Status err = qps_.execute(scope, code);
  if (err != qps::kOk) {
    qps_.dump_error(stderr);
    FAIL() << "QuickJS exception thrown: " << qps::StatusName(err);
  }
}

}  // namespace
