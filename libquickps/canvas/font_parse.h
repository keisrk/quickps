#ifndef QUICKPS_CANVAS_FONT_PARSE_H_
#define QUICKPS_CANVAS_FONT_PARSE_H_

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifndef QPS_MAX_FONT_FAMILIES
#define QPS_MAX_FONT_FAMILIES 16
#endif
#ifndef QPS_MAX_FONT_NAME_LEN
#define QPS_MAX_FONT_NAME_LEN 128
#endif

/* Matches Blend2D BLFontStyle / BLFontWeight / BLFontStretch values without
 * requiring Blend2D headers in the pure-C parser (for standalone CBMC). */
enum {
  QPS_FONT_STYLE_NORMAL = 0,
  QPS_FONT_STYLE_OBLIQUE = 1,
  QPS_FONT_STYLE_ITALIC = 2,
};

enum {
  QPS_FONT_WEIGHT_LIGHT = 300,
  QPS_FONT_WEIGHT_NORMAL = 400,
  QPS_FONT_WEIGHT_BOLD = 700,
};

enum {
  QPS_FONT_STRETCH_ULTRA_CONDENSED = 1,
  QPS_FONT_STRETCH_EXTRA_CONDENSED = 2,
  QPS_FONT_STRETCH_CONDENSED = 3,
  QPS_FONT_STRETCH_SEMI_CONDENSED = 4,
  QPS_FONT_STRETCH_NORMAL = 5,
  QPS_FONT_STRETCH_SEMI_EXPANDED = 6,
  QPS_FONT_STRETCH_EXPANDED = 7,
  QPS_FONT_STRETCH_EXTRA_EXPANDED = 8,
  QPS_FONT_STRETCH_ULTRA_EXPANDED = 9,
};

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  uint32_t style;
  uint32_t weight;
  uint32_t stretch;
  bool small_caps;
  float size_px;
  size_t family_count;
  char families[QPS_MAX_FONT_FAMILIES][QPS_MAX_FONT_NAME_LEN];
} qps_parsed_font_spec_t;

void qps_parsed_font_spec_init_default(qps_parsed_font_spec_t *spec);

bool qps_try_parse_css_font(const char *input, size_t len,
                            qps_parsed_font_spec_t *out);
bool qps_try_parse_css_font_cstr(const char *input,
                                 qps_parsed_font_spec_t *out);

bool qps_try_parse_css_letter_spacing(const char *input, size_t len,
                                      double font_size_px, double *out_px);
bool qps_try_parse_css_letter_spacing_cstr(const char *input,
                                           double font_size_px,
                                           double *out_px);

#ifdef __cplusplus
}
#endif

#endif /* QUICKPS_CANVAS_FONT_PARSE_H_ */
