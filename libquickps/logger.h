#ifndef QUICKPS_LOGGER_H_
#define QUICKPS_LOGGER_H_

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
  QPS_LOG_DEBUG = 0,
  QPS_LOG_INFO = 1,
  QPS_LOG_WARN = 2,
  QPS_LOG_ERROR = 3,
  QPS_LOG_OFF = 4,
} qps_log_level_t;

void qps_log_set_level(qps_log_level_t level);
qps_log_level_t qps_log_get_level(void);

void qps_log_debug(const char *fmt, ...);
void qps_log_info(const char *fmt, ...);
void qps_log_warn(const char *fmt, ...);
void qps_log_error(const char *fmt, ...);

#ifdef __cplusplus
}
#endif

#endif /* QUICKPS_LOGGER_H_ */
