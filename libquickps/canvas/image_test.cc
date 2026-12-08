#include "libquickps/canvas/image.h"

#include <gtest/gtest.h>

#include <cstdlib>
#include <filesystem>
#include <string>

#include "libquickps/canvas/context.h"

namespace {

std::filesystem::path FindSmileyPath() {
  std::filesystem::path p("examples/smiley.png");
  if (std::filesystem::exists(p)) {
    return p;
  }
  if (const char* src_root = std::getenv("MESON_SOURCE_ROOT")) {
    p = std::filesystem::path(src_root) / "examples" / "smiley.png";
    if (std::filesystem::exists(p)) {
      return p;
    }
  }
  return "../../examples/smiley.png";
}

TEST(ImageTest, CreateDimensionsAndOwnedImageRaii) {
  qps::OwnedImage img;
  EXPECT_FALSE(img.ok());

  ASSERT_EQ(qps::Image::Create(10, 20, img), qps::kOk);
  ASSERT_TRUE(img.ok());
  EXPECT_EQ(img.value().width(), 10);
  EXPECT_EQ(img.value().height(), 20);
  EXPECT_EQ(img.value().natural_width(), 0);
  EXPECT_EQ(img.value().natural_height(), 0);
  EXPECT_TRUE(img.value().complete());
  EXPECT_STREQ(img.value().src(), "");
  EXPECT_STREQ(img.value().cross_origin(), "");

  img.value().SetWidth(30);
  img.value().SetHeight(40);
  EXPECT_EQ(img.value().width(), 30);
  EXPECT_EQ(img.value().height(), 40);

  img.value().SetCrossOrigin("anonymous");
  EXPECT_STREQ(img.value().cross_origin(), "anonymous");
  img.value().SetCrossOrigin(nullptr);
  EXPECT_STREQ(img.value().cross_origin(), "");

  qps::OwnedImage other;
  img.swap(other);
  EXPECT_FALSE(img.ok());
  ASSERT_TRUE(other.ok());

  qps::Image* raw = other.release();
  EXPECT_FALSE(other.ok());
  ASSERT_NE(raw, nullptr);
  other.reset(raw);
  other.reset(raw);  // Self-reset must be safe.
  ASSERT_TRUE(other.ok());
  other.reset();
  EXPECT_FALSE(other.ok());
}

TEST(ImageTest, LoadFromFileAndSetSrc) {
  auto smiley_path = FindSmileyPath();
  ASSERT_TRUE(std::filesystem::exists(smiley_path));

  qps::OwnedImage img;
  ASSERT_EQ(qps::Image::Create(0, 0, img), qps::kOk);
  EXPECT_FALSE(img.value().LoadFromFile(nullptr));
  EXPECT_FALSE(img.value().LoadFromFile("/nonexistent/smiley.png"));
  EXPECT_FALSE(img.value().complete());

  // Direct filesystem path via SetSrc must not decode.
  img.value().SetSrc(smiley_path.c_str());
  EXPECT_EQ(img.value().natural_width(), 0);
  EXPECT_FALSE(img.value().complete());

  ASSERT_TRUE(img.value().LoadFromFile(smiley_path.c_str()));
  EXPECT_TRUE(img.value().complete());
  EXPECT_EQ(img.value().natural_width(), 200);
  EXPECT_EQ(img.value().natural_height(), 200);
  EXPECT_EQ(img.value().width(), 200);
  EXPECT_EQ(img.value().height(), 200);
  EXPECT_NE(img.value().surface_const(), nullptr);
}

TEST(ImageTest, SetSrcDataUrlDecode) {
  qps::OwnedCanvas canvas;
  ASSERT_EQ(qps::Canvas::Create(6, 4, canvas), qps::kOk);
  qps::DataUrl url;
  ASSERT_EQ(canvas.value().ToDataUrl("image/png", url), qps::kOk);
  ASSERT_TRUE(url.ok());

  qps::OwnedImage img;
  ASSERT_EQ(qps::Image::Create(0, 0, img), qps::kOk);
  img.value().SetSrc(url.c_str());
  EXPECT_TRUE(img.value().complete());
  EXPECT_EQ(img.value().natural_width(), 6);
  EXPECT_EQ(img.value().natural_height(), 4);
  EXPECT_STREQ(img.value().src(), url.c_str());

  // Invalid data URL does not crash; clearing src resets surface & complete.
  img.value().SetSrc("data:image/png;base64,!!!invalid!!!");
  img.value().SetSrc(nullptr);
  EXPECT_FALSE(img.value().complete());
  EXPECT_EQ(img.value().natural_width(), 0);
  EXPECT_STREQ(img.value().src(), "");
}

}  // namespace
