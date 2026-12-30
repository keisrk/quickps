#include "libquickps/canvas/bl.h"

#include <gtest/gtest.h>

namespace {

TEST(BlRaiiTest, StackWrappersLifecycle) {
  qps::BlImage default_img;
  EXPECT_NE(default_img.raw(), nullptr);

  qps::BlImage img(16, 16, BL_FORMAT_PRGB32);
  BLImageData data{};
  ASSERT_EQ(bl_image_get_data(img.raw(), &data), BL_SUCCESS);
  EXPECT_EQ(data.size.w, 16);
  EXPECT_EQ(data.size.h, 16);

  {
    qps::BlContext ctx(img.raw());
    EXPECT_NE(ctx.raw(), nullptr);
    qps::BlPath path;
    bl_path_move_to(path.raw(), 0.0, 0.0);
    bl_path_line_to(path.raw(), 10.0, 10.0);
    bl_context_fill_geometry(ctx.raw(), BL_GEOMETRY_TYPE_PATH_D, path.raw());
  }

  qps::BlContext default_ctx;
  qps::BlFont font;
  qps::BlFontData font_data;
  qps::BlFontFace font_face;
  qps::BlArray arr(BL_OBJECT_TYPE_ARRAY_FLOAT64);
  qps::BlImageCodec codec;
  qps::BlGlyphBuffer glyph_buf;
  qps::BlVar var;
  qps::BlStrokeOptions stroke_opts;

  EXPECT_NE(default_ctx.raw(), nullptr);
  EXPECT_NE(font.raw(), nullptr);
  EXPECT_NE(font_data.raw(), nullptr);
  EXPECT_NE(font_face.raw(), nullptr);
  EXPECT_NE(arr.raw(), nullptr);
  EXPECT_NE(codec.raw(), nullptr);
  EXPECT_NE(glyph_buf.raw(), nullptr);
  EXPECT_NE(var.raw(), nullptr);
  EXPECT_NE(stroke_opts.raw(), nullptr);
}

}  // namespace
