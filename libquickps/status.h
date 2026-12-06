#ifndef QUICKPS_STATUS_H_
#define QUICKPS_STATUS_H_

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef uint32_t qps_status_t;

#define QPS_OK ((qps_status_t)0u)

/* Stride-partitioned error ranges (1024 codes per subproject slot). */
#define QPS_STATUS_STRIDE_BITS 10u
#define QPS_STATUS_STRIDE (1u << QPS_STATUS_STRIDE_BITS)
#define QPS_STATUS_BEGIN(slot) ((qps_status_t)((slot) * QPS_STATUS_STRIDE))
#define QPS_STATUS_SLOT(status) ((uint32_t)((status) >> QPS_STATUS_STRIDE_BITS))

#if defined(__GNUC__) || defined(__clang__)
#define QPS_NODISCARD __attribute__((warn_unused_result))
#else
#define QPS_NODISCARD
#endif

typedef enum {
  QPS_SLOT_CORE = 0,    /* 0..1023: common cross-cutting errors + libquickps */
  QPS_SLOT_CANVAS = 1,  /* 1024..2047: libquickps/canvas */
  QPS_SLOT_PAPERJS = 2, /* 2048..3071: paperjs / QuickJS bridge */
  QPS_SLOT_CLI = 3,     /* 3072..4095: quickps (qpsc) */
} qps_status_slot_t;

/* Common Slot-0 errors usable by any subproject without duplication. */
typedef enum {
  QPS_ERR_INVALID_ARG = 1,
  QPS_ERR_OOM = 2,
  QPS_ERR_IO = 3,
  QPS_ERR_NOT_FOUND = 4,
  QPS_ERR_INTERNAL = 5,
} qps_core_err_t;

/* PaperJS / QuickJS bridge errors (Slot 2). */
typedef enum {
  QPS_JS_ERR_EXCEPTION = QPS_STATUS_BEGIN(QPS_SLOT_PAPERJS) + 1,
  QPS_JS_ERR_MODULE_LOAD = QPS_STATUS_BEGIN(QPS_SLOT_PAPERJS) + 2,
  QPS_JS_ERR_COMPILE = QPS_STATUS_BEGIN(QPS_SLOT_PAPERJS) + 3,
  QPS_JS_ERR_EXECUTE = QPS_STATUS_BEGIN(QPS_SLOT_PAPERJS) + 4,
} qps_js_err_t;

/* CLI errors (Slot 3). */
typedef enum {
  QPS_CLI_ERR_USAGE = QPS_STATUS_BEGIN(QPS_SLOT_CLI) + 1,
  QPS_CLI_ERR_INPUT_READ = QPS_STATUS_BEGIN(QPS_SLOT_CLI) + 2,
  QPS_CLI_ERR_OUTPUT_WRITE = QPS_STATUS_BEGIN(QPS_SLOT_CLI) + 3,
} qps_cli_err_t;

const char* qps_status_name(qps_status_t status);

#ifdef __cplusplus
}
#endif

#endif /* QUICKPS_STATUS_H_ */
