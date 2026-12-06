#ifndef QUICKPS_LOGGER_H_
#define QUICKPS_LOGGER_H_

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

void LogDebug(const char* fmt, ...);
void LogInfo(const char* fmt, ...);
void LogWarn(const char* fmt, ...);
void LogError(const char* fmt, ...);

}  // namespace qps

#endif  // QUICKPS_LOGGER_H_
