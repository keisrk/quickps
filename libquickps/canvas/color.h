#ifndef QUICKPS_CANVAS_COLOR_H_
#define QUICKPS_CANVAS_COLOR_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  float r;
  float g;
  float b;
  float a;
} qps_color_t;

qps_color_t qps_color_create(uint32_t rgba);
bool qps_color_try_parse(const char *str, size_t len, qps_color_t *out);
bool qps_color_try_parse_cstr(const char *str, qps_color_t *out);
qps_color_t qps_color_from_string(const char *str);
bool qps_color_eq(qps_color_t lhs, qps_color_t rhs);

#ifdef __cplusplus
}
#endif

#endif /* QUICKPS_CANVAS_COLOR_H_ */
