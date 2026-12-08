#include "libquickps/logger.h"

#include <gtest/gtest.h>

namespace {

TEST(LoggerTest, LevelRoundtripAndSilentLogCalls) {
  const qps::LogLevel saved = qps::GetLogLevel();

  qps::SetLogLevel(qps::LogLevel::kDebug);
  EXPECT_EQ(qps::GetLogLevel(), qps::LogLevel::kDebug);
  qps::SetLogLevel(qps::LogLevel::kInfo);
  EXPECT_EQ(qps::GetLogLevel(), qps::LogLevel::kInfo);
  qps::SetLogLevel(qps::LogLevel::kWarn);
  EXPECT_EQ(qps::GetLogLevel(), qps::LogLevel::kWarn);
  qps::SetLogLevel(qps::LogLevel::kError);
  EXPECT_EQ(qps::GetLogLevel(), qps::LogLevel::kError);
  qps::SetLogLevel(qps::LogLevel::kOff);
  EXPECT_EQ(qps::GetLogLevel(), qps::LogLevel::kOff);

  // Filtered calls at kOff must not crash or leak.
  qps::LogDebug("debug %d", 1);
  qps::LogInfo("info %s", "test");
  qps::LogWarn("warn %d", 2);
  qps::LogError("error %d", 3);

  qps::SetLogLevel(saved);
}

}  // namespace
