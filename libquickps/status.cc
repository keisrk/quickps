#include "libquickps/canvas/status.h"

#include "libquickps/status.h"

const char* qps_status_name(qps_status_t status) {
  switch (status) {
    case QPS_OK:
      return "QPS_OK";
    case QPS_ERR_INVALID_ARG:
      return "QPS_ERR_INVALID_ARG";
    case QPS_ERR_OOM:
      return "QPS_ERR_OOM";
    case QPS_ERR_IO:
      return "QPS_ERR_IO";
    case QPS_ERR_NOT_FOUND:
      return "QPS_ERR_NOT_FOUND";
    case QPS_ERR_INTERNAL:
      return "QPS_ERR_INTERNAL";
    case QPS_CANVAS_ERR_INVALID_DIM:
      return "QPS_CANVAS_ERR_INVALID_DIM";
    case QPS_CANVAS_ERR_LOCK_FAILED:
      return "QPS_CANVAS_ERR_LOCK_FAILED";
    case QPS_CANVAS_ERR_CODEC:
      return "QPS_CANVAS_ERR_CODEC";
    case QPS_CANVAS_ERR_FONT_LOAD:
      return "QPS_CANVAS_ERR_FONT_LOAD";
    case QPS_CANVAS_ERR_IMAGE_LOAD:
      return "QPS_CANVAS_ERR_IMAGE_LOAD";
    case QPS_CANVAS_ERR_SURFACE_ALLOC:
      return "QPS_CANVAS_ERR_SURFACE_ALLOC";
    case QPS_JS_ERR_EXCEPTION:
      return "QPS_JS_ERR_EXCEPTION";
    case QPS_JS_ERR_MODULE_LOAD:
      return "QPS_JS_ERR_MODULE_LOAD";
    case QPS_JS_ERR_COMPILE:
      return "QPS_JS_ERR_COMPILE";
    case QPS_JS_ERR_EXECUTE:
      return "QPS_JS_ERR_EXECUTE";
    case QPS_CLI_ERR_USAGE:
      return "QPS_CLI_ERR_USAGE";
    case QPS_CLI_ERR_INPUT_READ:
      return "QPS_CLI_ERR_INPUT_READ";
    case QPS_CLI_ERR_OUTPUT_WRITE:
      return "QPS_CLI_ERR_OUTPUT_WRITE";
    default:
      return "QPS_ERR_UNKNOWN";
  }
}
