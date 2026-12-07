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

  void InitColor(Color color);
  void InitGradient(const BLGradientCore& grad);
  void InitPattern(const BLPatternCore& pat);
  void InitCopy(const Style& src);
  void Destroy();
};

}  // namespace qps

#endif  // QUICKPS_CANVAS_STYLE_H_
