#include "libquickps/canvas/style.h"

namespace qps {

void StyleInitColor(Style* style, qps::Color color) {
  style->kind = StyleKind::kColor;
  style->u.color = color;
}

void StyleInitGradient(Style* style, const BLGradientCore* grad) {
  style->kind = StyleKind::kGradient;
  bl_gradient_init_weak(&style->u.gradient, grad);
}

void StyleInitPattern(Style* style, const BLPatternCore* pat) {
  style->kind = StyleKind::kPattern;
  bl_pattern_init_weak(&style->u.pattern, pat);
}

void StyleInitCopy(Style* dst, const Style* src) {
  dst->kind = src->kind;
  switch (src->kind) {
    case StyleKind::kColor:
      dst->u.color = src->u.color;
      break;
    case StyleKind::kGradient:
      bl_gradient_init_weak(&dst->u.gradient, &src->u.gradient);
      break;
    case StyleKind::kPattern:
      bl_pattern_init_weak(&dst->u.pattern, &src->u.pattern);
      break;
  }
}

void StyleDestroy(Style* style) {
  if (style == nullptr) {
    return;
  }
  switch (style->kind) {
    case StyleKind::kColor:
      break;
    case StyleKind::kGradient:
      bl_gradient_destroy(&style->u.gradient);
      break;
    case StyleKind::kPattern:
      bl_pattern_destroy(&style->u.pattern);
      break;
  }
  style->kind = StyleKind::kColor;
  style->u.color = qps::MakeColor(0x000000FFu);
}

}  // namespace qps
