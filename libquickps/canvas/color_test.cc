#include "libquickps/canvas/color.h"

#include <gtest/gtest.h>

namespace {

qps::Color MakeColor(float r, float g, float b, float a) {
  qps::Color c = {r, g, b, a};
  return c;
}

TEST(ColorTest, CssParserBasic) {
  auto black = qps::ColorFromString("black");
  auto red = qps::ColorFromString("red");
  auto green = qps::ColorFromString("green");
  auto blue = qps::ColorFromString("blue");
  EXPECT_TRUE(qps::ColorEquals(black, qps::ColorFromString("rgba(0,0,0,1)")));
  EXPECT_TRUE(qps::ColorEquals(red, qps::ColorFromString("rgb(255,0,0)")));
  EXPECT_TRUE(
      qps::ColorEquals(green, qps::ColorFromString("hsla(120,100%,25%,1)")));
  EXPECT_TRUE(
      qps::ColorEquals(blue, qps::ColorFromString("hsl(240,100%,50%)")));
}

TEST(ColorTest, HexFormats) {
  EXPECT_TRUE(
      qps::ColorEquals(qps::ColorFromString("#f00"), MakeColor(1, 0, 0, 1)));
  EXPECT_TRUE(qps::ColorEquals(qps::ColorFromString("#0F08"),
                               MakeColor(0, 1, 0, 0x88 / 255.0f)));
  EXPECT_TRUE(
      qps::ColorEquals(qps::ColorFromString("#0000ff"), MakeColor(0, 0, 1, 1)));
  EXPECT_TRUE(qps::ColorEquals(qps::ColorFromString("#FF000080"),
                               MakeColor(1, 0, 0, 0x80 / 255.0f)));
  EXPECT_TRUE(qps::ColorEquals(qps::ColorFromString("  #AaBbCc  "),
                               qps::MakeColor(0xAABBCCFFu)));
}

TEST(ColorTest, RgbAndRgbaVariants) {
  EXPECT_TRUE(qps::ColorEquals(qps::ColorFromString("rgb(255, 0, 128)"),
                               MakeColor(1.0f, 0.0f, 128.0f / 255.0f, 1.0f)));
  EXPECT_TRUE(
      qps::ColorEquals(qps::ColorFromString("RGBA( 255 , 0 , 0 , 0.5 )"),
                       MakeColor(1.0f, 0.0f, 0.0f, 0.5f)));
  EXPECT_TRUE(qps::ColorEquals(qps::ColorFromString("rgb(100%, 0%, 50%)"),
                               MakeColor(1.0f, 0.0f, 0.5f, 1.0f)));
  EXPECT_TRUE(qps::ColorEquals(qps::ColorFromString("rgb(255 0 0 / 50%)"),
                               MakeColor(1.0f, 0.0f, 0.0f, 0.5f)));
  EXPECT_TRUE(qps::ColorEquals(qps::ColorFromString("rgb(100% 50% 0% / 0.25)"),
                               MakeColor(1.0f, 0.5f, 0.0f, 0.25f)));
  EXPECT_TRUE(qps::ColorEquals(qps::ColorFromString("rgba(300, -20, 0, 1.5)"),
                               MakeColor(1.0f, 0.0f, 0.0f, 1.0f)));
}

TEST(ColorTest, HslAndHslaVariants) {
  EXPECT_TRUE(qps::ColorEquals(qps::ColorFromString("hsl(45, 100%, 50%)"),
                               MakeColor(1.0f, 0.75f, 0.0f, 1.0f)));
  EXPECT_TRUE(qps::ColorEquals(qps::ColorFromString("hsl(-120, 100%, 50%)"),
                               MakeColor(0.0f, 0.0f, 1.0f, 1.0f)));
  EXPECT_TRUE(
      qps::ColorEquals(qps::ColorFromString("hsla(120deg, 100%, 50%, 50%)"),
                       MakeColor(0.0f, 1.0f, 0.0f, 0.5f)));
  EXPECT_TRUE(
      qps::ColorEquals(qps::ColorFromString("hsl(0.5turn 100% 50% / 0.25)"),
                       MakeColor(0.0f, 1.0f, 1.0f, 0.25f)));
  EXPECT_TRUE(qps::ColorEquals(qps::ColorFromString("hsl(200grad, 100%, 50%)"),
                               MakeColor(0.0f, 1.0f, 1.0f, 1.0f)));
}

TEST(ColorTest, NamedColorsCaseInsensitive) {
  EXPECT_TRUE(qps::ColorEquals(qps::ColorFromString("RebeccaPurple"),
                               qps::MakeColor(0x663399FFu)));
  EXPECT_TRUE(qps::ColorEquals(qps::ColorFromString("  CORNFLOWERBLUE "),
                               qps::MakeColor(0x6495EDFFu)));
  EXPECT_TRUE(qps::ColorEquals(qps::ColorFromString("transparent"),
                               MakeColor(0.0f, 0.0f, 0.0f, 0.0f)));
}

TEST(ColorTest, InvalidColors) {
  qps::Color out;
  EXPECT_FALSE(qps::TryParseColorCstr("", &out));
  EXPECT_FALSE(qps::TryParseColorCstr("#12", &out));
  EXPECT_FALSE(qps::TryParseColorCstr("#12345", &out));
  EXPECT_FALSE(qps::TryParseColorCstr("#1234567", &out));
  EXPECT_FALSE(qps::TryParseColorCstr("#gggggg", &out));
  EXPECT_FALSE(qps::TryParseColorCstr("rgb(255, 0)", &out));
  EXPECT_FALSE(qps::TryParseColorCstr("rgb(255, 0, 50%)", &out));
  EXPECT_FALSE(qps::TryParseColorCstr("rgb(255, 0, 0 / 0.5)", &out));
  EXPECT_FALSE(qps::TryParseColorCstr("hsl(120, 50, 50%)", &out));
  EXPECT_FALSE(qps::TryParseColorCstr("unknowncolor", &out));
  EXPECT_TRUE(qps::ColorEquals(qps::ColorFromString("unknowncolor"),
                               MakeColor(0.0f, 0.0f, 0.0f, 1.0f)));
}

}  // namespace
