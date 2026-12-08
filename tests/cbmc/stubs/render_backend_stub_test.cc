// Stub conformance test for tests/cbmc/stubs/render_backend_stub.cc.
// Linked against the REAL production adapter (render_backend_bl.cc), NOT the
// stub, to verify that production satisfies every precondition, postcondition,
// and failure mode modeled by the CBMC stub.

#include <gtest/gtest.h>

#include <cstdint>

#include "libquickps/canvas/bl.h"
#include "libquickps/canvas/render_backend.h"

namespace {

TEST(RenderBackendConformanceTest, DashArrayContractAndNullSafety) {
  // Null safety on raw backend calls.
  qps::RenderBackend::DashDestroy(nullptr);
  qps::RenderBackend::DashReserve(nullptr, 4);
  qps::RenderBackend::DashAppend(nullptr, nullptr, 0);
  qps::RenderBackend::DashAssign(nullptr, nullptr, 0);
  EXPECT_EQ(qps::RenderBackend::DashSize(nullptr), 0U);
  EXPECT_EQ(qps::RenderBackend::DashData(nullptr), nullptr);

  qps::DashArray dash;
  ASSERT_NE(dash.raw_impl(), nullptr);
  EXPECT_EQ(dash.size(), 0U);

  dash.Reserve(4);
  const double a[] = {2.0, 4.0};
  dash.Assign(a, 2);
  ASSERT_EQ(dash.size(), 2U);
  const double* d = dash.data();
  ASSERT_NE(d, nullptr);
  EXPECT_DOUBLE_EQ(d[0], 2.0);
  EXPECT_DOUBLE_EQ(d[1], 4.0);

  const double b[] = {6.0};
  dash.Append(b, 1);
  ASSERT_EQ(dash.size(), 3U);
  d = dash.data();
  ASSERT_NE(d, nullptr);
  EXPECT_DOUBLE_EQ(d[2], 6.0);
}

TEST(RenderBackendConformanceTest, SurfaceContractAndFailureModes) {
  // Null and invalid argument failure modes modeled in render_backend_stub.cc.
  qps::RenderBackend::SurfaceDestroyHandle(nullptr);
  qps::RenderBackend::SurfaceReset(nullptr);
  qps::RenderBackend::SurfaceClearAll(nullptr);
  EXPECT_FALSE(qps::RenderBackend::SurfaceAlloc(nullptr, 8, 8));
  EXPECT_FALSE(qps::RenderBackend::SurfaceReadFromFile(nullptr, "x.png"));
  EXPECT_FALSE(qps::RenderBackend::SurfaceReadFromData(nullptr, nullptr, 0));

  int w = -1;
  int h = -1;
  EXPECT_FALSE(qps::RenderBackend::SurfaceGetSize(nullptr, w, h));

  qps::RenderSurface surf;
  EXPECT_TRUE(surf.is_empty());
  EXPECT_EQ(surf.Create(0, 8), qps::kCanvasErrInvalidDim);
  EXPECT_EQ(surf.Create(8, -1), qps::kCanvasErrInvalidDim);
  EXPECT_TRUE(surf.is_empty());

  ASSERT_EQ(surf.Create(16, 12), qps::kOk);
  EXPECT_FALSE(surf.is_empty());
  EXPECT_EQ(surf.width(), 16);
  EXPECT_EQ(surf.height(), 12);
  surf.ClearAll();
  surf.Reset();
  EXPECT_TRUE(surf.is_empty());

  // Direct handle ReadFromFile / ReadFromData failure modes + GetSize.
  void* raw = qps::RenderBackend::SurfaceCreateHandle();
  ASSERT_NE(raw, nullptr);
  EXPECT_FALSE(qps::RenderBackend::SurfaceAlloc(raw, 0, 10));
  EXPECT_FALSE(qps::RenderBackend::SurfaceReadFromFile(raw, nullptr));
  EXPECT_FALSE(
      qps::RenderBackend::SurfaceReadFromFile(raw, "/nonexistent/file.png"));
  const uint8_t garbage[] = {0x00, 0x01, 0x02, 0x03};
  EXPECT_FALSE(qps::RenderBackend::SurfaceReadFromData(raw, nullptr, 4));
  EXPECT_FALSE(qps::RenderBackend::SurfaceReadFromData(raw, garbage, 0));
  EXPECT_FALSE(
      qps::RenderBackend::SurfaceReadFromData(raw, garbage, sizeof(garbage)));

  ASSERT_TRUE(qps::RenderBackend::SurfaceAlloc(raw, 10, 6));
  ASSERT_TRUE(qps::RenderBackend::SurfaceGetSize(raw, w, h));
  EXPECT_EQ(w, 10);
  EXPECT_EQ(h, 6);
  qps::RenderBackend::SurfaceDestroyHandle(raw);
}

TEST(RenderBackendConformanceTest, LockSurfaceAndStrokeDash) {
  qps::BlImage img(8, 6, BL_FORMAT_PRGB32);
  qps::BlContext bl_ctx(img.raw());
  qps::RenderCtxHandle handle = {bl_ctx.raw(), img.raw()};

  qps::SurfaceView read_view{};
  ASSERT_TRUE(qps::RenderBackend::LockSurfaceRead(handle, read_view));
  EXPECT_NE(read_view.pixels, nullptr);
  EXPECT_EQ(read_view.width, 8);
  EXPECT_EQ(read_view.height, 6);
  EXPECT_GE(read_view.stride, 8 * 4);

  qps::SurfaceView write_view{};
  ASSERT_TRUE(qps::RenderBackend::LockSurfaceWrite(handle, write_view));
  EXPECT_NE(write_view.pixels, nullptr);
  EXPECT_EQ(write_view.width, 8);
  EXPECT_EQ(write_view.height, 6);

  qps::DashArray in_dash;
  const double segs[] = {3.0, 5.0};
  in_dash.Assign(segs, 2);
  qps::RenderBackend::SetStrokeDash(handle, in_dash);

  qps::DashArray out_dash;
  qps::RenderBackend::GetStrokeDash(handle, out_dash);
  ASSERT_EQ(out_dash.size(), 2U);
  const double* out_data = out_dash.data();
  ASSERT_NE(out_data, nullptr);
  EXPECT_DOUBLE_EQ(out_data[0], 3.0);
  EXPECT_DOUBLE_EQ(out_data[1], 5.0);

  // Clearing the dash array with an empty DashArray resets stroke dash.
  qps::DashArray empty_dash;
  qps::RenderBackend::SetStrokeDash(handle, empty_dash);
  qps::DashArray cleared_dash;
  qps::RenderBackend::GetStrokeDash(handle, cleared_dash);
  EXPECT_EQ(cleared_dash.size(), 0U);
}

}  // namespace
