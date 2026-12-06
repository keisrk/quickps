#include <gtest/gtest.h>
#include <libquickps/quickps.h>

#include <cstdlib>
#include <filesystem>

namespace {

class QuickPsTest : public ::testing::Test {
 protected:
  void SetUp() override { ASSERT_EQ(qps_init(&qps_), QPS_OK); }
  void TearDown() override { qps_terminate(&qps_); }

  qps_t qps_{};
};

TEST_F(QuickPsTest, Init) {
  JSValue canvas = JS_UNDEFINED;
  ASSERT_EQ(qps_create_canvas(&qps_, 640, 480, &canvas), QPS_OK);

  JSValue global = JS_GetGlobalObject(qps_.ctx);
  JSValue self = JS_GetPropertyStr(qps_.ctx, global, "self");
  JSValue window = JS_GetPropertyStr(qps_.ctx, self, "window");
  JSValue ctor = JS_GetPropertyStr(qps_.ctx, window, "HTMLCanvasElement");
  EXPECT_TRUE(JS_IsInstanceOf(qps_.ctx, canvas, ctor));
  JS_FreeValue(qps_.ctx, ctor);
  JS_FreeValue(qps_.ctx, window);
  JS_FreeValue(qps_.ctx, self);
  JS_FreeValue(qps_.ctx, global);

  JSValue scope = JS_UNDEFINED;
  ASSERT_EQ(qps_setup(&qps_, canvas, &scope), QPS_OK);
  JS_FreeValue(qps_.ctx, scope);
}

struct DrawnState {
  int width = 0;
  int height = 0;
};

static void OnDrawRecord(qps_canvas_t *cvs, void *ud) {
  auto *st = static_cast<DrawnState *>(ud);
  st->width = qps_canvas_width(cvs);
  st->height = qps_canvas_height(cvs);
}

TEST_F(QuickPsTest, DefineScope) {
  DrawnState state;
  qps_scope_config_t cfg = {};
  cfg.width = 800;
  cfg.height = 600;
  cfg.on_draw = OnDrawRecord;
  cfg.on_draw_user_data = &state;

  JSValue canvas = JS_UNDEFINED;
  ASSERT_EQ(qps_define_scope(&qps_, &cfg, &canvas), QPS_OK);

  JSValue scope = JS_UNDEFINED;
  ASSERT_EQ(qps_setup(&qps_, canvas, &scope), QPS_OK);

  JSValue code = JS_UNDEFINED;
  ASSERT_EQ(qps_compile(
                &qps_,
                "var p = new Path.Circle([100, 100], 50); p.fillColor = 'red';",
                &code),
            QPS_OK);
  ASSERT_EQ(qps_execute(&qps_, scope, code), QPS_OK);
  EXPECT_EQ(state.width, 800);
  EXPECT_EQ(state.height, 600);

  JS_FreeValue(qps_.ctx, code);
  JS_FreeValue(qps_.ctx, scope);
}

TEST_F(QuickPsTest, RegisterImageAndResolveViaRaster) {
  std::filesystem::path smiley_path("examples/smiley.png");
  if (!std::filesystem::exists(smiley_path)) {
    if (const char *src_root = std::getenv("MESON_SOURCE_ROOT")) {
      smiley_path = std::filesystem::path(src_root) / "examples" / "smiley.png";
    } else {
      smiley_path = "../../examples/smiley.png";
    }
  }
  ASSERT_TRUE(std::filesystem::exists(smiley_path));

  ASSERT_EQ(qps_register_image(&qps_, "smiley", smiley_path.c_str()), QPS_OK);

  JSValue canvas = JS_UNDEFINED;
  ASSERT_EQ(qps_create_canvas(&qps_, 400, 400, &canvas), QPS_OK);
  JSValue scope = JS_UNDEFINED;
  ASSERT_EQ(qps_setup(&qps_, canvas, &scope), QPS_OK);

  const char *kScript = R"(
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

  JSValue code = JS_UNDEFINED;
  ASSERT_EQ(qps_compile(&qps_, kScript, &code), QPS_OK);
  qps_status_t err = qps_execute(&qps_, scope, code);
  if (err != QPS_OK) {
    qps_dump_error(qps_.ctx, stderr);
    FAIL() << "QuickJS exception thrown: " << qps_status_name(err);
  }

  JS_FreeValue(qps_.ctx, code);
  JS_FreeValue(qps_.ctx, scope);
}

}  // namespace
