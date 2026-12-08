#include "libquickps/status.h"

#include <gtest/gtest.h>

#include "libquickps/canvas/status.h"

namespace {

TEST(StatusTest, SlotPartitioning) {
  EXPECT_EQ(qps::StatusBegin(qps::kSlotCore), 0U);
  EXPECT_EQ(qps::StatusBegin(qps::kSlotCanvas), 1024U);
  EXPECT_EQ(qps::StatusBegin(qps::kSlotPaperJs), 2048U);
  EXPECT_EQ(qps::StatusBegin(qps::kSlotCli), 3072U);

  EXPECT_EQ(qps::StatusSlotOf(qps::kOk), qps::kSlotCore);
  EXPECT_EQ(qps::StatusSlotOf(qps::kErrOom), qps::kSlotCore);
  EXPECT_EQ(qps::StatusSlotOf(qps::kCanvasErrInvalidDim), qps::kSlotCanvas);
  EXPECT_EQ(qps::StatusSlotOf(qps::kJsErrCompile), qps::kSlotPaperJs);
  EXPECT_EQ(qps::StatusSlotOf(qps::kCliErrUsage), qps::kSlotCli);
}

TEST(StatusTest, StatusNames) {
  EXPECT_STREQ(qps::StatusName(qps::kOk), "kOk");
  EXPECT_STREQ(qps::StatusName(qps::kErrInvalidArg), "kErrInvalidArg");
  EXPECT_STREQ(qps::StatusName(qps::kErrOom), "kErrOom");
  EXPECT_STREQ(qps::StatusName(qps::kErrIo), "kErrIo");
  EXPECT_STREQ(qps::StatusName(qps::kErrNotFound), "kErrNotFound");
  EXPECT_STREQ(qps::StatusName(qps::kErrInternal), "kErrInternal");

  EXPECT_STREQ(qps::StatusName(qps::kCanvasErrInvalidDim),
               "kCanvasErrInvalidDim");
  EXPECT_STREQ(qps::StatusName(qps::kCanvasErrLockFailed),
               "kCanvasErrLockFailed");
  EXPECT_STREQ(qps::StatusName(qps::kCanvasErrCodec), "kCanvasErrCodec");
  EXPECT_STREQ(qps::StatusName(qps::kCanvasErrFontLoad), "kCanvasErrFontLoad");
  EXPECT_STREQ(qps::StatusName(qps::kCanvasErrImageLoad),
               "kCanvasErrImageLoad");
  EXPECT_STREQ(qps::StatusName(qps::kCanvasErrSurfaceAlloc),
               "kCanvasErrSurfaceAlloc");

  EXPECT_STREQ(qps::StatusName(qps::kJsErrException), "kJsErrException");
  EXPECT_STREQ(qps::StatusName(qps::kJsErrModuleLoad), "kJsErrModuleLoad");
  EXPECT_STREQ(qps::StatusName(qps::kJsErrCompile), "kJsErrCompile");
  EXPECT_STREQ(qps::StatusName(qps::kJsErrExecute), "kJsErrExecute");

  EXPECT_STREQ(qps::StatusName(qps::kCliErrUsage), "kCliErrUsage");
  EXPECT_STREQ(qps::StatusName(qps::kCliErrInputRead), "kCliErrInputRead");
  EXPECT_STREQ(qps::StatusName(qps::kCliErrOutputWrite), "kCliErrOutputWrite");

  EXPECT_STREQ(qps::StatusName(99999U), "kErrUnknown");
}

}  // namespace
