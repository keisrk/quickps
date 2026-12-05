#ifndef QUICKPS_CANVAS_STYLE_H_
#define QUICKPS_CANVAS_STYLE_H_

#include <blend2d/blend2d.h>
#include <libquickps/canvas/color.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
  QPS_STYLE_COLOR = 0,
  QPS_STYLE_GRADIENT = 1,
  QPS_STYLE_PATTERN = 2,
} qps_style_kind_t;

typedef struct {
  qps_style_kind_t kind;
  union {
    qps_color_t color;
    BLGradientCore gradient;
    BLPatternCore pattern;
  } u;
} qps_style_t;

void qps_style_init_color(qps_style_t *style, qps_color_t color);
void qps_style_init_gradient(qps_style_t *style, const BLGradientCore *grad);
void qps_style_init_pattern(qps_style_t *style, const BLPatternCore *pat);
void qps_style_init_copy(qps_style_t *dst, const qps_style_t *src);
void qps_style_destroy(qps_style_t *style);

#ifdef __cplusplus
}
#endif

#endif /* QUICKPS_CANVAS_STYLE_H_ */
