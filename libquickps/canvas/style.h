#ifndef QUICKPS_CANVAS_STYLE_H_
#define QUICKPS_CANVAS_STYLE_H_

#include <blend2d/blend2d.h>

#include "libquickps/canvas/color.h"

namespace qps {

enum class StyleKind {
  kColor = 0,
  kGradient = 1,
  kPattern = 2,
};

struct Style {
  StyleKind kind;
  union {
    Color color;
    BLGradientCore gradient;
    BLPatternCore pattern;
  } u;
};

void StyleInitColor(Style& style, Color color);
void StyleInitGradient(Style& style, const BLGradientCore& grad);
void StyleInitPattern(Style& style, const BLPatternCore& pat);
void StyleInitCopy(Style& dst, const Style& src);
void StyleDestroy(Style& style);

}  // namespace qps

#endif  // QUICKPS_CANVAS_STYLE_H_
