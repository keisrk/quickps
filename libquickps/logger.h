#ifndef QUICKPS_LOGGER_H_
#define QUICKPS_LOGGER_H_

#include "libquickps/status.h"

namespace qps {

enum class LogLevel {
  kDebug = 0,
  kInfo = 1,
  kWarn = 2,
  kError = 3,
  kOff = 4,
};

void SetLogLevel(LogLevel level);
LogLevel GetLogLevel();

void LogDebug(const char* QPS_NONNULL fmt, ...);
void LogInfo(const char* QPS_NONNULL fmt, ...);
void LogWarn(const char* QPS_NONNULL fmt, ...);
void LogError(const char* QPS_NONNULL fmt, ...);

}  // namespace qps

#endif  // QUICKPS_LOGGER_H_
