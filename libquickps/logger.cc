#include "libquickps/logger.h"

#include <stdarg.h>
#include <stdio.h>

static qps_log_level_t g_log_level = QPS_LOG_WARN;

void qps_log_set_level(qps_log_level_t level) { g_log_level = level; }

qps_log_level_t qps_log_get_level(void) { return g_log_level; }

static void log_vprint(qps_log_level_t level, const char* prefix,
                       const char* fmt, va_list ap) {
  if (g_log_level > level) {
    return;
  }
  fprintf(stderr, "%s ", prefix);
  vfprintf(stderr, fmt, ap);
  fputc('\n', stderr);
}

void qps_log_debug(const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  log_vprint(QPS_LOG_DEBUG, "[DEBUG]", fmt, ap);
  va_end(ap);
}

void qps_log_info(const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  log_vprint(QPS_LOG_INFO, "[INFO] ", fmt, ap);
  va_end(ap);
}

void qps_log_warn(const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  log_vprint(QPS_LOG_WARN, "[WARN] ", fmt, ap);
  va_end(ap);
}

void qps_log_error(const char* fmt, ...) {
  va_list ap;
  va_start(ap, fmt);
  log_vprint(QPS_LOG_ERROR, "[ERROR]", fmt, ap);
  va_end(ap);
}
