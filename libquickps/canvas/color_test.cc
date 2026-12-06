#include "libquickps/canvas/color.h"

#include <gtest/gtest.h>

namespace {

qps_color_t MakeColor(float r, float g, float b, float a) {
  qps_color_t c = {r, g, b, a};
  return c;
}

TEST(ColorTest, CssParserBasic) {
  auto black = qps_color_from_string("black");
  auto red = qps_color_from_string("red");
  auto green = qps_color_from_string("green");
  auto blue = qps_color_from_string("blue");
  EXPECT_TRUE(qps_color_eq(black, qps_color_from_string("rgba(0,0,0,1)")));
  EXPECT_TRUE(qps_color_eq(red, qps_color_from_string("rgb(255,0,0)")));
  EXPECT_TRUE(
      qps_color_eq(green, qps_color_from_string("hsla(120,100%,25%,1)")));
  EXPECT_TRUE(qps_color_eq(blue, qps_color_from_string("hsl(240,100%,50%)")));
}

TEST(ColorTest, HexFormats) {
  EXPECT_TRUE(
      qps_color_eq(qps_color_from_string("#f00"), MakeColor(1, 0, 0, 1)));
  EXPECT_TRUE(qps_color_eq(qps_color_from_string("#0F08"),
                           MakeColor(0, 1, 0, 0x88 / 255.0f)));
  EXPECT_TRUE(
      qps_color_eq(qps_color_from_string("#0000ff"), MakeColor(0, 0, 1, 1)));
  EXPECT_TRUE(qps_color_eq(qps_color_from_string("#FF000080"),
                           MakeColor(1, 0, 0, 0x80 / 255.0f)));
  EXPECT_TRUE(qps_color_eq(qps_color_from_string("  #AaBbCc  "),
                           qps_color_create(0xAABBCCFFu)));
}

TEST(ColorTest, RgbAndRgbaVariants) {
  EXPECT_TRUE(qps_color_eq(qps_color_from_string("rgb(255, 0, 128)"),
                           MakeColor(1.0f, 0.0f, 128.0f / 255.0f, 1.0f)));
  EXPECT_TRUE(qps_color_eq(qps_color_from_string("RGBA( 255 , 0 , 0 , 0.5 )"),
                           MakeColor(1.0f, 0.0f, 0.0f, 0.5f)));
  EXPECT_TRUE(qps_color_eq(qps_color_from_string("rgb(100%, 0%, 50%)"),
                           MakeColor(1.0f, 0.0f, 0.5f, 1.0f)));
  EXPECT_TRUE(qps_color_eq(qps_color_from_string("rgb(255 0 0 / 50%)"),
                           MakeColor(1.0f, 0.0f, 0.0f, 0.5f)));
  EXPECT_TRUE(qps_color_eq(qps_color_from_string("rgb(100% 50% 0% / 0.25)"),
                           MakeColor(1.0f, 0.5f, 0.0f, 0.25f)));
  EXPECT_TRUE(qps_color_eq(qps_color_from_string("rgba(300, -20, 0, 1.5)"),
                           MakeColor(1.0f, 0.0f, 0.0f, 1.0f)));
}

TEST(ColorTest, HslAndHslaVariants) {
  EXPECT_TRUE(qps_color_eq(qps_color_from_string("hsl(45, 100%, 50%)"),
                           MakeColor(1.0f, 0.75f, 0.0f, 1.0f)));
  EXPECT_TRUE(qps_color_eq(qps_color_from_string("hsl(-120, 100%, 50%)"),
                           MakeColor(0.0f, 0.0f, 1.0f, 1.0f)));
  EXPECT_TRUE(
      qps_color_eq(qps_color_from_string("hsla(120deg, 100%, 50%, 50%)"),
                   MakeColor(0.0f, 1.0f, 0.0f, 0.5f)));
  EXPECT_TRUE(
      qps_color_eq(qps_color_from_string("hsl(0.5turn 100% 50% / 0.25)"),
                   MakeColor(0.0f, 1.0f, 1.0f, 0.25f)));
  EXPECT_TRUE(qps_color_eq(qps_color_from_string("hsl(200grad, 100%, 50%)"),
                           MakeColor(0.0f, 1.0f, 1.0f, 1.0f)));
}

TEST(ColorTest, NamedColorsCaseInsensitive) {
  EXPECT_TRUE(qps_color_eq(qps_color_from_string("RebeccaPurple"),
                           qps_color_create(0x663399FFu)));
  EXPECT_TRUE(qps_color_eq(qps_color_from_string("  CORNFLOWERBLUE "),
                           qps_color_create(0x6495EDFFu)));
  EXPECT_TRUE(qps_color_eq(qps_color_from_string("transparent"),
                           MakeColor(0.0f, 0.0f, 0.0f, 0.0f)));
}

TEST(ColorTest, InvalidColors) {
  qps_color_t out;
  EXPECT_FALSE(qps_color_try_parse_cstr("", &out));
  EXPECT_FALSE(qps_color_try_parse_cstr("#12", &out));
  EXPECT_FALSE(qps_color_try_parse_cstr("#12345", &out));
  EXPECT_FALSE(qps_color_try_parse_cstr("#1234567", &out));
  EXPECT_FALSE(qps_color_try_parse_cstr("#gggggg", &out));
  EXPECT_FALSE(qps_color_try_parse_cstr("rgb(255, 0)", &out));
  EXPECT_FALSE(qps_color_try_parse_cstr("rgb(255, 0, 50%)", &out));
  EXPECT_FALSE(qps_color_try_parse_cstr("rgb(255, 0, 0 / 0.5)", &out));
  EXPECT_FALSE(qps_color_try_parse_cstr("hsl(120, 50, 50%)", &out));
  EXPECT_FALSE(qps_color_try_parse_cstr("unknowncolor", &out));
  EXPECT_TRUE(qps_color_eq(qps_color_from_string("unknowncolor"),
                           MakeColor(0.0f, 0.0f, 0.0f, 1.0f)));
}

}  // namespace
