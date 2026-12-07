#ifndef QUICKPS_CANVAS_FONT_PARSE_H_
#define QUICKPS_CANVAS_FONT_PARSE_H_

#include <stddef.h>
#include <stdint.h>

#include "libquickps/status.h"

#ifndef QPS_MAX_FONT_FAMILIES
#define QPS_MAX_FONT_FAMILIES 16
#endif
#ifndef QPS_MAX_FONT_NAME_LEN
#define QPS_MAX_FONT_NAME_LEN 128
#endif

namespace qps {

static const size_t kMaxFontFamilies = QPS_MAX_FONT_FAMILIES;
static const size_t kMaxFontNameLen = QPS_MAX_FONT_NAME_LEN;

// Matches Blend2D BLFontStyle / BLFontWeight / BLFontStretch values without
// requiring Blend2D headers in the standalone CBMC parser.
enum FontStyle : uint32_t {
  kFontStyleNormal = 0,
  kFontStyleOblique = 1,
  kFontStyleItalic = 2,
};

enum FontWeight : uint32_t {
  kFontWeightLight = 300,
  kFontWeightNormal = 400,
  kFontWeightBold = 700,
};

enum FontStretch : uint32_t {
  kFontStretchUltraCondensed = 1,
  kFontStretchExtraCondensed = 2,
  kFontStretchCondensed = 3,
  kFontStretchSemiCondensed = 4,
  kFontStretchNormal = 5,
  kFontStretchSemiExpanded = 6,
  kFontStretchExpanded = 7,
  kFontStretchExtraExpanded = 8,
  kFontStretchUltraExpanded = 9,
};

struct ParsedFontSpec {
  uint32_t style;
  uint32_t weight;
  uint32_t stretch;
  bool small_caps;
  float size_px;
  size_t family_count;
  char families[QPS_MAX_FONT_FAMILIES][QPS_MAX_FONT_NAME_LEN];
};

void InitDefaultFontSpec(ParsedFontSpec& spec);

QPS_NODISCARD bool TryParseCssFont(const char* QPS_NULLABLE input, size_t len,
                                   ParsedFontSpec& out);
QPS_NODISCARD bool TryParseCssFont(const char* QPS_NULLABLE input,
                                   ParsedFontSpec& out);

QPS_NODISCARD bool TryParseCssLetterSpacing(const char* QPS_NULLABLE input,
                                            size_t len, double font_size_px,
                                            double& out_px);
QPS_NODISCARD bool TryParseCssLetterSpacing(const char* QPS_NULLABLE input,
                                            double font_size_px,
                                            double& out_px);

}  // namespace qps

#endif  // QUICKPS_CANVAS_FONT_PARSE_H_
