#include "libquickps/canvas/style.h"

namespace qps {

void Style::InitColor(qps::Color color) {
  kind = StyleKind::kColor;
  u.color = color;
}

void Style::InitGradient(const BLGradientCore& grad) {
  kind = StyleKind::kGradient;
  bl_gradient_init_weak(&u.gradient, &grad);
}

void Style::InitPattern(const BLPatternCore& pat) {
  kind = StyleKind::kPattern;
  bl_pattern_init_weak(&u.pattern, &pat);
}

void Style::InitCopy(const Style& src) {
  kind = src.kind;
  switch (src.kind) {
    case StyleKind::kColor:
      u.color = src.u.color;
      break;
    case StyleKind::kGradient:
      bl_gradient_init_weak(&u.gradient, &src.u.gradient);
      break;
    case StyleKind::kPattern:
      bl_pattern_init_weak(&u.pattern, &src.u.pattern);
      break;
  }
}

void Style::Destroy() {
  switch (kind) {
    case StyleKind::kColor:
      break;
    case StyleKind::kGradient:
      bl_gradient_destroy(&u.gradient);
      break;
    case StyleKind::kPattern:
      bl_pattern_destroy(&u.pattern);
      break;
  }
  kind = StyleKind::kColor;
  u.color = qps::MakeColor(0x000000FFu);
}

}  // namespace qps
