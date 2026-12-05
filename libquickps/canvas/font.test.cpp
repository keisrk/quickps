#include <gtest/gtest.h>
#include <libquickps/canvas/font.h>

namespace {

TEST(FontParserTest, BasicCssFontShorthands) {
  qps_parsed_font_spec_t spec;
  ASSERT_TRUE(qps_try_parse_css_font_cstr("12px sans-serif", &spec));
  EXPECT_EQ(spec.style, static_cast<uint32_t>(BL_FONT_STYLE_NORMAL));
  EXPECT_EQ(spec.weight, static_cast<uint32_t>(BL_FONT_WEIGHT_NORMAL));
  EXPECT_EQ(spec.stretch, static_cast<uint32_t>(BL_FONT_STRETCH_NORMAL));
  EXPECT_FALSE(spec.small_caps);
  EXPECT_FLOAT_EQ(spec.size_px, 12.0f);
  ASSERT_EQ(spec.family_count, 1U);
  EXPECT_STREQ(spec.families[0], "sans-serif");
}

TEST(FontParserTest, StyleWeightVariantAndQuotedFamilies) {
  qps_parsed_font_spec_t spec;
  ASSERT_TRUE(qps_try_parse_css_font_cstr(
      "italic small-caps bold 24px/1.4 \"Helvetica Neue\", 'ABeeZee', "
      "sans-serif",
      &spec));
  EXPECT_EQ(spec.style, static_cast<uint32_t>(BL_FONT_STYLE_ITALIC));
  EXPECT_EQ(spec.weight, static_cast<uint32_t>(BL_FONT_WEIGHT_BOLD));
  EXPECT_TRUE(spec.small_caps);
  EXPECT_FLOAT_EQ(spec.size_px, 24.0f);
  ASSERT_EQ(spec.family_count, 3U);
  EXPECT_STREQ(spec.families[0], "Helvetica Neue");
  EXPECT_STREQ(spec.families[1], "ABeeZee");
  EXPECT_STREQ(spec.families[2], "sans-serif");
}

TEST(FontParserTest, NumericWeightObliqueStretchAndPtUnits) {
  qps_parsed_font_spec_t spec;
  ASSERT_TRUE(qps_try_parse_css_font_cstr(
      "oblique 600 condensed 18pt Times New Roman", &spec));
  EXPECT_EQ(spec.style, static_cast<uint32_t>(BL_FONT_STYLE_OBLIQUE));
  EXPECT_EQ(spec.weight, 600U);
  EXPECT_EQ(spec.stretch, static_cast<uint32_t>(BL_FONT_STRETCH_CONDENSED));
  EXPECT_FLOAT_EQ(spec.size_px, 24.0f);
  ASSERT_EQ(spec.family_count, 1U);
  EXPECT_STREQ(spec.families[0], "Times New Roman");
}

TEST(FontParserTest, RejectsInvalidCssFonts) {
  qps_parsed_font_spec_t spec;
  EXPECT_FALSE(qps_try_parse_css_font_cstr("", &spec));
  EXPECT_FALSE(qps_try_parse_css_font_cstr("sans-serif", &spec));
  EXPECT_FALSE(qps_try_parse_css_font_cstr("12px", &spec));
  EXPECT_FALSE(qps_try_parse_css_font_cstr("-12px sans-serif", &spec));
  EXPECT_FALSE(qps_try_parse_css_font_cstr("0px sans-serif", &spec));
  EXPECT_FALSE(qps_try_parse_css_font_cstr("12px \"unclosed", &spec));
  EXPECT_FALSE(qps_try_parse_css_font_cstr("12px inherit", &spec));
  EXPECT_FALSE(qps_try_parse_css_font_cstr("unknown-style 12px sans-serif",
                                           &spec));
}

TEST(FontParserTest, LetterSpacingUnits) {
  double px = 0.0;
  ASSERT_TRUE(qps_try_parse_css_letter_spacing_cstr("normal", 20.0, &px));
  EXPECT_DOUBLE_EQ(px, 0.0);
  ASSERT_TRUE(qps_try_parse_css_letter_spacing_cstr("4px", 20.0, &px));
  EXPECT_DOUBLE_EQ(px, 4.0);
  ASSERT_TRUE(qps_try_parse_css_letter_spacing_cstr("0.1em", 20.0, &px));
  EXPECT_DOUBLE_EQ(px, 2.0);
  ASSERT_TRUE(qps_try_parse_css_letter_spacing_cstr("-0.05em", 20.0, &px));
  EXPECT_DOUBLE_EQ(px, -1.0);
  EXPECT_FALSE(qps_try_parse_css_letter_spacing_cstr("invalid", 20.0, &px));
}

TEST(FontRegistryTest, ResolvesByFamilyNameAndFallback) {
  qps_font_registry_t *registry = qps_font_registry_get();

  qps_parsed_font_spec_t abeezee_spec;
  ASSERT_TRUE(qps_try_parse_css_font_cstr("32px ABeeZee", &abeezee_spec));
  BLFontCore font;
  bl_font_init(&font);
  qps_font_registry_resolve(registry, &abeezee_spec, &font);
  EXPECT_FLOAT_EQ(bl_font_get_size(&font), 32.0f);

  BLFontFaceCore face;
  bl_font_face_init(&face);
  bl_font_get_face(&font, &face);
  BLStringCore fam;
  bl_string_init(&fam);
  bl_font_face_get_family_name(&face, &fam);
  EXPECT_STREQ(bl_string_get_data(&fam), "ABeeZee");
  bl_string_destroy(&fam);
  bl_font_face_destroy(&face);
  bl_font_destroy(&font);

  qps_parsed_font_spec_t fallback_spec;
  ASSERT_TRUE(qps_try_parse_css_font_cstr(
      "20px NonExistentFontFamily, sans-serif", &fallback_spec));
  BLFontCore fallback_font;
  bl_font_init(&fallback_font);
  qps_font_registry_resolve(registry, &fallback_spec, &fallback_font);
  EXPECT_FLOAT_EQ(bl_font_get_size(&fallback_font), 20.0f);
  bl_font_destroy(&fallback_font);
}

}  // namespace
