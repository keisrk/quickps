#include "libquickps/logger.h"

#include <stdarg.h>
#include <stdio.h>

namespace qps {
namespace {

LogLevel g_log_level = LogLevel::kWarn;

void LogVprint(LogLevel level, const char* prefix, const char* fmt,
               va_list ap) {
  if (g_log_level > level) {
    return;
  }
  fprintf(stderr, "%s ", prefix);
  vfprintf(stderr, fmt, ap);
  fputc('\n', stderr);
}

}  // namespace

void SetLogLevel(LogLevel level) { g_log_level = level; }

LogLevel GetLogLevel() { return g_log_level; }

void LogDebug(const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  LogVprint(LogLevel::kDebug, "[DEBUG]", fmt, ap);
  va_end(ap);
}

void LogInfo(const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  LogVprint(LogLevel::kInfo, "[INFO] ", fmt, ap);
  va_end(ap);
}

void LogWarn(const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  LogVprint(LogLevel::kWarn, "[WARN] ", fmt, ap);
  va_end(ap);
}

void LogError(const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  LogVprint(LogLevel::kError, "[ERROR]", fmt, ap);
  va_end(ap);
}

}  // namespace qps
