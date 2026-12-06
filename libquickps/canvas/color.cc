#include "libquickps/canvas/color.h"

#include "libquickps/canvas/strutil.h"
#ifdef __CPROVER__
extern "C" float fmodf(float, float);
#else
#include <math.h>
#endif
#include <string.h>

#define QPS_COLOR_EPSILON 0.00197f
#define QPS_PI_F 3.14159265358979323846f

static float clampf(float v, float lo, float hi) {
  if (v < lo) return lo;
  if (v > hi) return hi;
  return v;
}

static int hex_digit_value(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

static bool parse_hex(qps_sv_t hex, qps_color_t* out) {
  if (hex.len != 3 && hex.len != 4 && hex.len != 6 && hex.len != 8) {
    return false;
  }
  uint32_t value = 0;
  for (size_t i = 0; i < hex.len; i++) {
    int d = hex_digit_value(hex.data[i]);
    if (d < 0) {
      return false;
    }
    value = (value << 4) | (uint32_t)d;
  }

  if (hex.len == 3) {
    uint32_t r = (value >> 8) & 0xFu;
    uint32_t g = (value >> 4) & 0xFu;
    uint32_t b = value & 0xFu;
    *out = qps_color_create(((r * 0x11u) << 24) | ((g * 0x11u) << 16) |
                            ((b * 0x11u) << 8) | 0xFFu);
    return true;
  }
  if (hex.len == 4) {
    uint32_t r = (value >> 12) & 0xFu;
    uint32_t g = (value >> 8) & 0xFu;
    uint32_t b = (value >> 4) & 0xFu;
    uint32_t a = value & 0xFu;
    *out = qps_color_create(((r * 0x11u) << 24) | ((g * 0x11u) << 16) |
                            ((b * 0x11u) << 8) | (a * 0x11u));
    return true;
  }
  if (hex.len == 6) {
    *out = qps_color_create((value << 8) | 0xFFu);
    return true;
  }
  *out = qps_color_create(value);
  return true;
}

typedef struct {
  float value;
  qps_sv_t unit;
} parsed_number_t;

static bool parse_number_and_unit(qps_sv_t token, parsed_number_t* out) {
  token = qps_sv_trim(token);
  if (token.len == 0) {
    return false;
  }
  double val = 0.0;
  size_t consumed = 0;
  if (!qps_sv_parse_double_prefix(token, &val, &consumed)) {
    return false;
  }
  float fval = (float)val;
  if (!qps_is_finite_float(fval)) {
    return false;
  }
  qps_sv_t unit = {token.data + consumed, token.len - consumed};
  for (size_t i = 0; i < unit.len; i++) {
    if (qps_is_css_space(unit.data[i])) {
      return false;
    }
  }
  out->value = fval;
  out->unit = unit;
  return true;
}

typedef struct {
  qps_sv_t tokens[4];
  size_t count;
} arg_list_t;

static bool split_function_args(qps_sv_t body, arg_list_t* out) {
  body = qps_sv_trim(body);
  if (body.len == 0) {
    return false;
  }

  out->count = 0;
  if (qps_sv_find_char(body, ',') != (size_t)-1) {
    if (qps_sv_find_char(body, '/') != (size_t)-1) {
      return false;
    }
    while (true) {
      if (out->count >= 4) {
        return false;
      }
      size_t comma = qps_sv_find_char(body, ',');
      if (comma == (size_t)-1) {
        qps_sv_t tok = qps_sv_trim(body);
        if (tok.len == 0) {
          return false;
        }
        out->tokens[out->count++] = tok;
        break;
      }
      qps_sv_t tok = qps_sv_trim(qps_sv_make(body.data, comma));
      if (tok.len == 0) {
        return false;
      }
      out->tokens[out->count++] = tok;
      body.data += comma + 1;
      body.len -= comma + 1;
    }
  } else {
    bool has_alpha = false;
    qps_sv_t alpha_part = {nullptr, 0};
    size_t slash = qps_sv_find_char(body, '/');
    if (slash != (size_t)-1) {
      qps_sv_t rest = {body.data + slash + 1, body.len - slash - 1};
      if (qps_sv_find_char(rest, '/') != (size_t)-1) {
        return false;
      }
      alpha_part = qps_sv_trim(rest);
      if (alpha_part.len == 0) {
        return false;
      }
      has_alpha = true;
      body = qps_sv_trim(qps_sv_make(body.data, slash));
    }

    while (body.len > 0) {
      if (out->count >= 3) {
        return false;
      }
      size_t i = 0;
      while (i < body.len && !qps_is_css_space(body.data[i])) {
        i++;
      }
      out->tokens[out->count++] = qps_sv_make(body.data, i);
      body = qps_sv_trim(qps_sv_make(body.data + i, body.len - i));
    }

    if (out->count != 3) {
      return false;
    }
    if (has_alpha) {
      out->tokens[out->count++] = alpha_part;
    }
  }

  return out->count == 3 || out->count == 4;
}

static bool parse_alpha(qps_sv_t token, float* out_alpha) {
  parsed_number_t p;
  if (!parse_number_and_unit(token, &p)) {
    return false;
  }
  if (p.unit.len == 0) {
    *out_alpha = clampf(p.value, 0.0f, 1.0f);
    return true;
  }
  if (p.unit.len == 1 && p.unit.data[0] == '%') {
    *out_alpha = clampf(p.value / 100.0f, 0.0f, 1.0f);
    return true;
  }
  return false;
}

static bool parse_rgb_args(qps_sv_t body, qps_color_t* out) {
  arg_list_t args;
  if (!split_function_args(body, &args)) {
    return false;
  }

  parsed_number_t comps[3];
  for (size_t i = 0; i < 3; i++) {
    if (!parse_number_and_unit(args.tokens[i], &comps[i])) {
      return false;
    }
  }

  bool is_percent = (comps[0].unit.len == 1 && comps[0].unit.data[0] == '%');
  float rgb[3];
  for (size_t i = 0; i < 3; i++) {
    if (is_percent) {
      if (comps[i].unit.len != 1 || comps[i].unit.data[0] != '%') {
        return false;
      }
      rgb[i] = clampf(comps[i].value / 100.0f, 0.0f, 1.0f);
    } else {
      if (comps[i].unit.len != 0) {
        return false;
      }
      rgb[i] = clampf(comps[i].value / 255.0f, 0.0f, 1.0f);
    }
  }

  float alpha = 1.0f;
  if (args.count == 4) {
    if (!parse_alpha(args.tokens[3], &alpha)) {
      return false;
    }
  }

  out->r = rgb[0];
  out->g = rgb[1];
  out->b = rgb[2];
  out->a = alpha;
  return true;
}

static bool parse_hue_degrees(qps_sv_t token, float* out_deg) {
  parsed_number_t p;
  if (!parse_number_and_unit(token, &p)) {
    return false;
  }
  if (p.unit.len == 0 || qps_sv_eq_ci(p.unit, "deg")) {
    *out_deg = p.value;
    return true;
  }
  if (qps_sv_eq_ci(p.unit, "grad")) {
    *out_deg = p.value * 0.9f;
    return true;
  }
  if (qps_sv_eq_ci(p.unit, "rad")) {
    *out_deg = p.value * (180.0f / QPS_PI_F);
    return true;
  }
  if (qps_sv_eq_ci(p.unit, "turn")) {
    *out_deg = p.value * 360.0f;
    return true;
  }
  return false;
}

static bool parse_percentage(qps_sv_t token, float* out_pct) {
  parsed_number_t p;
  if (!parse_number_and_unit(token, &p) || p.unit.len != 1 ||
      p.unit.data[0] != '%') {
    return false;
  }
  *out_pct = clampf(p.value, 0.0f, 100.0f);
  return true;
}

static float hsl_channel(float h, float s, float l, float n) {
  float k = fmodf(n + h / 30.0f, 12.0f);
  float a = s * (l < (1.0f - l) ? l : (1.0f - l));
  float m = k - 3.0f;
  if (9.0f - k < m) m = 9.0f - k;
  if (1.0f < m) m = 1.0f;
  if (m < -1.0f) m = -1.0f;
  return l - a * m;
}

static qps_color_t color_from_hsla(float hue, float saturation, float lightness,
                                   float alpha) {
  float h = fmodf(hue, 360.0f);
  if (h < 0.0f) {
    h += 360.0f;
  }
  float s = clampf(saturation, 0.0f, 100.0f) / 100.0f;
  float l = clampf(lightness, 0.0f, 100.0f) / 100.0f;
  qps_color_t c;
  c.r = hsl_channel(h, s, l, 0.0f);
  c.g = hsl_channel(h, s, l, 8.0f);
  c.b = hsl_channel(h, s, l, 4.0f);
  c.a = clampf(alpha, 0.0f, 1.0f);
  return c;
}

typedef struct {
  const char* name;
  uint32_t rgba;
} named_color_t;

static const named_color_t kNamedColors[149] = {
    {"aliceblue", 0xF0F8FFFFu},
    {"antiquewhite", 0xFAEBD7FFu},
    {"aqua", 0x00FFFFFFu},
    {"aquamarine", 0x7FFFD4FFu},
    {"azure", 0xF0FFFFFFu},
    {"beige", 0xF5F5DCFFu},
    {"bisque", 0xFFE4C4FFu},
    {"black", 0x000000FFu},
    {"blanchedalmond", 0xFFEBCDFFu},
    {"blue", 0x0000FFFFu},
    {"blueviolet", 0x8A2BE2FFu},
    {"brown", 0xA52A2AFFu},
    {"burlywood", 0xDEB887FFu},
    {"cadetblue", 0x5F9EA0FFu},
    {"chartreuse", 0x7FFF00FFu},
    {"chocolate", 0xD2691EFFu},
    {"coral", 0xFF7F50FFu},
    {"cornflowerblue", 0x6495EDFFu},
    {"cornsilk", 0xFFF8DCFFu},
    {"crimson", 0xDC143CFFu},
    {"cyan", 0x00FFFFFFu},
    {"darkblue", 0x00008BFFu},
    {"darkcyan", 0x008B8BFFu},
    {"darkgoldenrod", 0xB8860BFFu},
    {"darkgray", 0xA9A9A9FFu},
    {"darkgreen", 0x006400FFu},
    {"darkgrey", 0xA9A9A9FFu},
    {"darkkhaki", 0xBDB76BFFu},
    {"darkmagenta", 0x8B008BFFu},
    {"darkolivegreen", 0x556B2FFFu},
    {"darkorange", 0xFF8C00FFu},
    {"darkorchid", 0x9932CCFFu},
    {"darkred", 0x8B0000FFu},
    {"darksalmon", 0xE9967AFFu},
    {"darkseagreen", 0x8FBC8FFFu},
    {"darkslateblue", 0x483D8BFFu},
    {"darkslategray", 0x2F4F4FFFu},
    {"darkslategrey", 0x2F4F4FFFu},
    {"darkturquoise", 0x00CED1FFu},
    {"darkviolet", 0x9400D3FFu},
    {"deeppink", 0xFF1493FFu},
    {"deepskyblue", 0x00BFFFFFu},
    {"dimgray", 0x696969FFu},
    {"dimgrey", 0x696969FFu},
    {"dodgerblue", 0x1E90FFFFu},
    {"firebrick", 0xB22222FFu},
    {"floralwhite", 0xFFFAF0FFu},
    {"forestgreen", 0x228B22FFu},
    {"fuchsia", 0xFF00FFFFu},
    {"gainsboro", 0xDCDCDCFFu},
    {"ghostwhite", 0xF8F8FFFFu},
    {"gold", 0xFFD700FFu},
    {"goldenrod", 0xDAA520FFu},
    {"gray", 0x808080FFu},
    {"green", 0x008000FFu},
    {"greenyellow", 0xADFF2FFFu},
    {"grey", 0x808080FFu},
    {"honeydew", 0xF0FFF0FFu},
    {"hotpink", 0xFF69B4FFu},
    {"indianred", 0xCD5C5CFFu},
    {"indigo", 0x4B0082FFu},
    {"ivory", 0xFFFFF0FFu},
    {"khaki", 0xF0E68CFFu},
    {"lavender", 0xE6E6FAFFu},
    {"lavenderblush", 0xFFF0F5FFu},
    {"lawngreen", 0x7CFC00FFu},
    {"lemonchiffon", 0xFFFACDFFu},
    {"lightblue", 0xADD8E6FFu},
    {"lightcoral", 0xF08080FFu},
    {"lightcyan", 0xE0FFFFFFu},
    {"lightgoldenrodyellow", 0xFAFAD2FFu},
    {"lightgray", 0xD3D3D3FFu},
    {"lightgreen", 0x90EE90FFu},
    {"lightgrey", 0xD3D3D3FFu},
    {"lightpink", 0xFFB6C1FFu},
    {"lightsalmon", 0xFFA07AFFu},
    {"lightseagreen", 0x20B2AAFFu},
    {"lightskyblue", 0x87CEFAFFu},
    {"lightslategray", 0x778899FFu},
    {"lightslategrey", 0x778899FFu},
    {"lightsteelblue", 0xB0C4DEFFu},
    {"lightyellow", 0xFFFFE0FFu},
    {"lime", 0x00FF00FFu},
    {"limegreen", 0x32CD32FFu},
    {"linen", 0xFAF0E6FFu},
    {"magenta", 0xFF00FFFFu},
    {"maroon", 0x800000FFu},
    {"mediumaquamarine", 0x66CDAAFFu},
    {"mediumblue", 0x0000CDFFu},
    {"mediumorchid", 0xBA55D3FFu},
    {"mediumpurple", 0x9370DBFFu},
    {"mediumseagreen", 0x3CB371FFu},
    {"mediumslateblue", 0x7B68EEFFu},
    {"mediumspringgreen", 0x00FA9AFFu},
    {"mediumturquoise", 0x48D1CCFFu},
    {"mediumvioletred", 0xC71585FFu},
    {"midnightblue", 0x191970FFu},
    {"mintcream", 0xF5FFFAFFu},
    {"mistyrose", 0xFFE4E1FFu},
    {"moccasin", 0xFFE4B5FFu},
    {"navajowhite", 0xFFDEADFFu},
    {"navy", 0x000080FFu},
    {"oldlace", 0xFDF5E6FFu},
    {"olive", 0x808000FFu},
    {"olivedrab", 0x6B8E23FFu},
    {"orange", 0xFFA500FFu},
    {"orangered", 0xFF4500FFu},
    {"orchid", 0xDA70D6FFu},
    {"palegoldenrod", 0xEEE8AAFFu},
    {"palegreen", 0x98FB98FFu},
    {"paleturquoise", 0xAFEEEEFFu},
    {"palevioletred", 0xDB7093FFu},
    {"papayawhip", 0xFFEFD5FFu},
    {"peachpuff", 0xFFDAB9FFu},
    {"peru", 0xCD853FFFu},
    {"pink", 0xFFC0CBFFu},
    {"plum", 0xDDA0DDFFu},
    {"powderblue", 0xB0E0E6FFu},
    {"purple", 0x800080FFu},
    {"rebeccapurple", 0x663399FFu},
    {"red", 0xFF0000FFu},
    {"rosybrown", 0xBC8F8FFFu},
    {"royalblue", 0x4169E1FFu},
    {"saddlebrown", 0x8B4513FFu},
    {"salmon", 0xFA8072FFu},
    {"sandybrown", 0xF4A460FFu},
    {"seagreen", 0x2E8B57FFu},
    {"seashell", 0xFFF5EEFFu},
    {"sienna", 0xA0522DFFu},
    {"silver", 0xC0C0C0FFu},
    {"skyblue", 0x87CEEBFFu},
    {"slateblue", 0x6A5ACDFFu},
    {"slategray", 0x708090FFu},
    {"slategrey", 0x708090FFu},
    {"snow", 0xFFFAFAFFu},
    {"springgreen", 0x00FF7FFFu},
    {"steelblue", 0x4682B4FFu},
    {"tan", 0xD2B48CFFu},
    {"teal", 0x008080FFu},
    {"thistle", 0xD8BFD8FFu},
    {"tomato", 0xFF6347FFu},
    {"transparent", 0x00000000u},
    {"turquoise", 0x40E0D0FFu},
    {"violet", 0xEE82EEFFu},
    {"wheat", 0xF5DEB3FFu},
    {"white", 0xFFFFFFFFu},
    {"whitesmoke", 0xF5F5F5FFu},
    {"yellow", 0xFFFF00FFu},
    {"yellowgreen", 0x9ACD32FFu},
};

static bool parse_named_color(qps_sv_t sv, qps_color_t* out) {
  enum { MAX_NAME_LEN = 20 };
  if (sv.len == 0 || sv.len > MAX_NAME_LEN) {
    return false;
  }
  char lower[MAX_NAME_LEN + 1];
  for (size_t i = 0; i < sv.len; i++) {
    lower[i] = qps_tolower_ascii(sv.data[i]);
  }
  lower[sv.len] = '\0';

  size_t lo = 0;
  size_t hi = sizeof(kNamedColors) / sizeof(kNamedColors[0]);
  while (lo < hi) {
    size_t mid = lo + (hi - lo) / 2u;
    int cmp = strcmp(kNamedColors[mid].name, lower);
    if (cmp < 0) {
      lo = mid + 1u;
    } else if (cmp > 0) {
      hi = mid;
    } else {
      *out = qps_color_create(kNamedColors[mid].rgba);
      return true;
    }
  }
  return false;
}

qps_color_t qps_color_create(uint32_t rgba) {
  qps_color_t c;
  c.r = (float)(rgba >> 24) / 255.0f;
  c.g = (float)((rgba >> 16) & 0xFFu) / 255.0f;
  c.b = (float)((rgba >> 8) & 0xFFu) / 255.0f;
  c.a = (float)(rgba & 0xFFu) / 255.0f;
  return c;
}

static inline float abs_float(float v) { return v < 0.0f ? -v : v; }

bool qps_color_eq(qps_color_t lhs, qps_color_t rhs) {
  return abs_float(lhs.r - rhs.r) < QPS_COLOR_EPSILON &&
         abs_float(lhs.g - rhs.g) < QPS_COLOR_EPSILON &&
         abs_float(lhs.b - rhs.b) < QPS_COLOR_EPSILON &&
         abs_float(lhs.a - rhs.a) < QPS_COLOR_EPSILON;
}

bool qps_color_try_parse(const char* str, size_t len, qps_color_t* out) {
  if (str == nullptr || out == nullptr) {
    return false;
  }
  qps_sv_t sv = qps_sv_trim(qps_sv_make(str, len));
  if (sv.len == 0) {
    return false;
  }

  if (sv.data[0] == '#') {
    return parse_hex(qps_sv_make(sv.data + 1, sv.len - 1), out);
  }

  size_t open_paren = qps_sv_find_char(sv, '(');
  if (open_paren != (size_t)-1) {
    if (sv.data[sv.len - 1] != ')') {
      return false;
    }
    qps_sv_t fn = {sv.data, open_paren};
    qps_sv_t body = {sv.data + open_paren + 1, sv.len - open_paren - 2};

    if (qps_sv_eq_ci(fn, "rgb") || qps_sv_eq_ci(fn, "rgba")) {
      return parse_rgb_args(body, out);
    }
    if (qps_sv_eq_ci(fn, "hsl") || qps_sv_eq_ci(fn, "hsla")) {
      arg_list_t args;
      if (!split_function_args(body, &args)) {
        return false;
      }
      float hue = 0.0f, sat = 0.0f, light = 0.0f;
      if (!parse_hue_degrees(args.tokens[0], &hue) ||
          !parse_percentage(args.tokens[1], &sat) ||
          !parse_percentage(args.tokens[2], &light)) {
        return false;
      }
      float alpha = 1.0f;
      if (args.count == 4 && !parse_alpha(args.tokens[3], &alpha)) {
        return false;
      }
      *out = color_from_hsla(hue, sat, light, alpha);
      return true;
    }
    return false;
  }

  return parse_named_color(sv, out);
}

bool qps_color_try_parse_cstr(const char* str, qps_color_t* out) {
  if (str == nullptr) {
    return false;
  }
  return qps_color_try_parse(str, strlen(str), out);
}

qps_color_t qps_color_from_string(const char* str) {
  qps_color_t c;
  if (qps_color_try_parse_cstr(str, &c)) {
    return c;
  }
  return qps_color_create(0x000000FFu);
}
