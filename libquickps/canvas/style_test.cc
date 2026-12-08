#include "libquickps/canvas/style.h"

#include <gtest/gtest.h>

#include "libquickps/canvas/bl.h"

namespace {

TEST(StyleTest, ColorInitCopyAndDestroy) {
  qps::Style src{};
  qps::Color red = {1.0f, 0.0f, 0.0f, 1.0f};
  src.InitColor(red);
  EXPECT_EQ(src.kind, qps::StyleKind::kColor);
  EXPECT_TRUE(qps::ColorEquals(src.u.color, red));

  qps::Style copy{};
  copy.InitCopy(src);
  EXPECT_EQ(copy.kind, qps::StyleKind::kColor);
  EXPECT_TRUE(qps::ColorEquals(copy.u.color, red));

  src.Destroy();
  copy.Destroy();
}

TEST(StyleTest, GradientInitCopyAndDestroy) {
  BLGradientCore grad;
  BLLinearGradientValues vals = {0.0, 0.0, 100.0, 0.0};
  ASSERT_EQ(bl_gradient_init_as(&grad, BL_GRADIENT_TYPE_LINEAR, &vals,
                                BL_EXTEND_MODE_PAD, nullptr, 0, nullptr),
            BL_SUCCESS);
  ASSERT_EQ(bl_gradient_add_stop_rgba32(&grad, 0.0, 0xFFFF0000U), BL_SUCCESS);
  ASSERT_EQ(bl_gradient_add_stop_rgba32(&grad, 1.0, 0xFF0000FFU), BL_SUCCESS);

  qps::Style src{};
  src.InitGradient(grad);
  bl_gradient_destroy(&grad);
  EXPECT_EQ(src.kind, qps::StyleKind::kGradient);
  EXPECT_EQ(bl_gradient_get_size(&src.u.gradient), 2U);

  qps::Style copy{};
  copy.InitCopy(src);
  EXPECT_EQ(copy.kind, qps::StyleKind::kGradient);
  EXPECT_EQ(bl_gradient_get_size(&copy.u.gradient), 2U);

  src.Destroy();
  copy.Destroy();
}

TEST(StyleTest, PatternInitCopyAndDestroy) {
  qps::BlImage img(4, 4, BL_FORMAT_PRGB32);
  BLPatternCore pat;
  ASSERT_EQ(bl_pattern_init_as(&pat, img.raw(), nullptr, BL_EXTEND_MODE_REPEAT,
                               nullptr),
            BL_SUCCESS);

  qps::Style src{};
  src.InitPattern(pat);
  bl_pattern_destroy(&pat);
  EXPECT_EQ(src.kind, qps::StyleKind::kPattern);

  qps::Style copy{};
  copy.InitCopy(src);
  EXPECT_EQ(copy.kind, qps::StyleKind::kPattern);

  src.Destroy();
  copy.Destroy();
}

}  // namespace
