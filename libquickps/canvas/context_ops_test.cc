#include "libquickps/canvas/context_ops.h"

#include <gtest/gtest.h>

#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

#include "libquickps/canvas/bl.h"

namespace {

TEST(ContextOpsTest, PixelBufAndLineDashBufRaii) {
  qps::PixelBuf a;
  qps::PixelBuf b;
  EXPECT_FALSE(a.ok());
  EXPECT_EQ(a.size(), 0U);

  a.reset(static_cast<uint8_t*>(std::calloc(4, 1)), 4);
  ASSERT_TRUE(a.ok());
  a[0] = 42;
  a.reset(a.data(), 4);  // Self-reset must be safe.
  ASSERT_TRUE(a.ok());
  EXPECT_EQ(a[0], 42U);

  a.swap(b);
  EXPECT_FALSE(a.ok());
  ASSERT_TRUE(b.ok());
  EXPECT_EQ(b.size(), 4U);
  b.reset();
  EXPECT_FALSE(b.ok());

  qps::LineDashBuf d1;
  qps::LineDashBuf d2;
  d1.reset(static_cast<double*>(std::calloc(2, sizeof(double))), 2);
  ASSERT_TRUE(d1.ok());
  d1[0] = 5.0;
  d1[1] = 3.0;
  d1.reset(d1.data(), 2);
  d1.swap(d2);
  EXPECT_FALSE(d1.ok());
  ASSERT_TRUE(d2.ok());
  EXPECT_DOUBLE_EQ(d2[0], 5.0);
  double* released = d2.release();
  EXPECT_FALSE(d2.ok());
  std::free(released);
}

TEST(ContextOpsTest, PutAndGetImageDataWithDirtyRectAndClipping) {
  qps::BlImage surface(8, 8, BL_FORMAT_PRGB32);
  qps::BlContext bl_ctx(surface.raw());
  bl_context_clear_all(bl_ctx.raw());
  qps::RenderCtxHandle handle = {bl_ctx.raw(), surface.raw()};

  std::vector<uint8_t> src(4 * 4 * 4, 0);
  for (size_t i = 0; i < src.size(); i += 4) {
    src[i + 0] = 200;  // R
    src[i + 1] = 100;  // G
    src[i + 2] = 50;   // B
    src[i + 3] = 255;  // A
  }
  qps::PixelData pd = {4, 4, src.data(), src.size()};
  // Only copy the inner 2x2 region (1..3, 1..3) to canvas (2, 2).
  qps::RectI dirty = {1, 1, 2, 2};
  qps::ContextPutImageData(handle, pd, 2, 2, dirty);

  qps::PixelBuf out;
  ASSERT_EQ(qps::ContextGetImageData(handle, 2, 2, 4, 4, out), qps::kOk);
  ASSERT_EQ(out.size(), 4U * 4U * 4U);

  // Pixel (0, 0) in out corresponds to canvas (2, 2), outside dirty rect.
  EXPECT_EQ(out[3], 0U);
  // Pixel (1, 1) in out corresponds to canvas (3, 3), inside dirty rect.
  const size_t idx = (1U * 4U + 1U) * 4U;
  EXPECT_EQ(out[idx + 0], 200U);
  EXPECT_EQ(out[idx + 1], 100U);
  EXPECT_EQ(out[idx + 2], 50U);
  EXPECT_EQ(out[idx + 3], 255U);

  // Invalid dimensions rejected.
  qps::PixelBuf bad;
  EXPECT_EQ(qps::ContextGetImageData(handle, 0, 0, 0, 4, bad),
            qps::kCanvasErrInvalidDim);
  EXPECT_EQ(qps::ContextGetImageData(handle, 0, 0, -2, 4, bad),
            qps::kCanvasErrInvalidDim);
}

TEST(ContextOpsTest, SetAndGetLineDash) {
  qps::BlImage surface(8, 8, BL_FORMAT_PRGB32);
  qps::BlContext bl_ctx(surface.raw());
  qps::RenderCtxHandle handle = {bl_ctx.raw(), surface.raw()};

  // Odd count is duplicated per HTML5 Canvas spec.
  const double odd[] = {4.0, 2.0, 1.0};
  qps::ContextSetLineDash(handle, odd, 3);
  qps::LineDashBuf out;
  ASSERT_EQ(qps::ContextGetLineDash(handle, out), qps::kOk);
  ASSERT_EQ(out.size(), 6U);
  EXPECT_DOUBLE_EQ(out[0], 4.0);
  EXPECT_DOUBLE_EQ(out[3], 4.0);

  // Negative or non-finite segment is ignored (keeps previous dash).
  const double neg[] = {5.0, -1.0};
  qps::ContextSetLineDash(handle, neg, 2);
  ASSERT_EQ(qps::ContextGetLineDash(handle, out), qps::kOk);
  EXPECT_EQ(out.size(), 6U);

  const double nan_seg[] = {std::numeric_limits<double>::quiet_NaN(), 2.0};
  qps::ContextSetLineDash(handle, nan_seg, 2);
  ASSERT_EQ(qps::ContextGetLineDash(handle, out), qps::kOk);
  EXPECT_EQ(out.size(), 6U);

  // Empty array clears dash.
  qps::ContextSetLineDash(handle, nullptr, 0);
  ASSERT_EQ(qps::ContextGetLineDash(handle, out), qps::kOk);
  EXPECT_EQ(out.size(), 0U);
}

TEST(ContextOpsTest, SurfaceInitAndResize) {
  qps::RenderSurface surf;
  EXPECT_TRUE(surf.is_empty());

  ASSERT_EQ(qps::SurfaceInitAndResize(surf, 16, 16, 32, 24), qps::kOk);
  EXPECT_FALSE(surf.is_empty());
  EXPECT_EQ(surf.width(), 32);
  EXPECT_EQ(surf.height(), 24);

  // Zero init dims followed by valid resize succeeds.
  ASSERT_EQ(qps::SurfaceInitAndResize(surf, 0, 16, 10, 12), qps::kOk);
  EXPECT_EQ(surf.width(), 10);
  EXPECT_EQ(surf.height(), 12);

  // Exceeding kMaxCanvasDim is rejected.
  EXPECT_EQ(qps::SurfaceInitAndResize(surf, qps::kMaxCanvasDim + 1, 16, 32, 24),
            qps::kCanvasErrInvalidDim);
}

}  // namespace
