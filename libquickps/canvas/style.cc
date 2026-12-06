#include <libquickps/canvas/style.h>

void qps_style_init_color(qps_style_t* style, qps_color_t color) {
  style->kind = QPS_STYLE_COLOR;
  style->u.color = color;
}

void qps_style_init_gradient(qps_style_t* style, const BLGradientCore* grad) {
  style->kind = QPS_STYLE_GRADIENT;
  bl_gradient_init_weak(&style->u.gradient, grad);
}

void qps_style_init_pattern(qps_style_t* style, const BLPatternCore* pat) {
  style->kind = QPS_STYLE_PATTERN;
  bl_pattern_init_weak(&style->u.pattern, pat);
}

void qps_style_init_copy(qps_style_t* dst, const qps_style_t* src) {
  dst->kind = src->kind;
  switch (src->kind) {
    case QPS_STYLE_COLOR:
      dst->u.color = src->u.color;
      break;
    case QPS_STYLE_GRADIENT:
      bl_gradient_init_weak(&dst->u.gradient, &src->u.gradient);
      break;
    case QPS_STYLE_PATTERN:
      bl_pattern_init_weak(&dst->u.pattern, &src->u.pattern);
      break;
  }
}

void qps_style_destroy(qps_style_t* style) {
  if (style == nullptr) {
    return;
  }
  switch (style->kind) {
    case QPS_STYLE_COLOR:
      break;
    case QPS_STYLE_GRADIENT:
      bl_gradient_destroy(&style->u.gradient);
      break;
    case QPS_STYLE_PATTERN:
      bl_pattern_destroy(&style->u.pattern);
      break;
  }
  style->kind = QPS_STYLE_COLOR;
  style->u.color = qps_color_create(0x000000FFu);
}
