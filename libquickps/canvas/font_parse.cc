#include "libquickps/canvas/font_parse.h"

#include <string.h>

#include "libquickps/canvas/strutil.h"

void qps_parsed_font_spec_init_default(qps_parsed_font_spec_t* spec) {
  memset(spec, 0, sizeof(*spec));
  spec->style = QPS_FONT_STYLE_NORMAL;
  spec->weight = QPS_FONT_WEIGHT_NORMAL;
  spec->stretch = QPS_FONT_STRETCH_NORMAL;
  spec->small_caps = false;
  spec->size_px = 10.0f;
  spec->family_count = 1;
  memcpy(spec->families[0], "sans-serif", sizeof("sans-serif"));
}

static bool is_css_wide_keyword(qps_sv_t name) {
  return qps_sv_eq_ci(name, "inherit") || qps_sv_eq_ci(name, "initial") ||
         qps_sv_eq_ci(name, "unset") || qps_sv_eq_ci(name, "revert") ||
         qps_sv_eq_ci(name, "default");
}

static bool try_parse_font_stretch(qps_sv_t token, uint32_t* out) {
  if (qps_sv_eq_ci(token, "ultra-condensed")) {
    *out = QPS_FONT_STRETCH_ULTRA_CONDENSED;
    return true;
  }
  if (qps_sv_eq_ci(token, "extra-condensed")) {
    *out = QPS_FONT_STRETCH_EXTRA_CONDENSED;
    return true;
  }
  if (qps_sv_eq_ci(token, "condensed")) {
    *out = QPS_FONT_STRETCH_CONDENSED;
    return true;
  }
  if (qps_sv_eq_ci(token, "semi-condensed")) {
    *out = QPS_FONT_STRETCH_SEMI_CONDENSED;
    return true;
  }
  if (qps_sv_eq_ci(token, "semi-expanded")) {
    *out = QPS_FONT_STRETCH_SEMI_EXPANDED;
    return true;
  }
  if (qps_sv_eq_ci(token, "expanded")) {
    *out = QPS_FONT_STRETCH_EXPANDED;
    return true;
  }
  if (qps_sv_eq_ci(token, "extra-expanded")) {
    *out = QPS_FONT_STRETCH_EXTRA_EXPANDED;
    return true;
  }
  if (qps_sv_eq_ci(token, "ultra-expanded")) {
    *out = QPS_FONT_STRETCH_ULTRA_EXPANDED;
    return true;
  }
  return false;
}

static bool try_parse_font_weight(qps_sv_t token, uint32_t* out) {
  if (qps_sv_eq_ci(token, "bold") || qps_sv_eq_ci(token, "bolder")) {
    *out = QPS_FONT_WEIGHT_BOLD;
    return true;
  }
  if (qps_sv_eq_ci(token, "lighter")) {
    *out = QPS_FONT_WEIGHT_LIGHT;
    return true;
  }
  uint32_t weight = 0;
  if (qps_sv_parse_u32_exact(token, &weight) && weight >= 1u &&
      weight <= 1000u) {
    *out = weight;
    return true;
  }
  return false;
}

static bool try_parse_font_size_token(qps_sv_t token, float* out_px) {
  if (qps_sv_eq_ci(token, "xx-small")) {
    *out_px = 9.0f;
    return true;
  }
  if (qps_sv_eq_ci(token, "x-small")) {
    *out_px = 10.0f;
    return true;
  }
  if (qps_sv_eq_ci(token, "small")) {
    *out_px = 13.0f;
    return true;
  }
  if (qps_sv_eq_ci(token, "medium")) {
    *out_px = 16.0f;
    return true;
  }
  if (qps_sv_eq_ci(token, "large")) {
    *out_px = 18.0f;
    return true;
  }
  if (qps_sv_eq_ci(token, "x-large")) {
    *out_px = 24.0f;
    return true;
  }
  if (qps_sv_eq_ci(token, "xx-large")) {
    *out_px = 32.0f;
    return true;
  }
  if (qps_sv_eq_ci(token, "xxx-large")) {
    *out_px = 48.0f;
    return true;
  }
  if (qps_sv_eq_ci(token, "smaller")) {
    *out_px = 13.0f;
    return true;
  }
  if (qps_sv_eq_ci(token, "larger")) {
    *out_px = 19.0f;
    return true;
  }

  if (token.len == 0) {
    return false;
  }

  double dval = 0.0;
  size_t consumed = 0;
  if (!qps_sv_parse_double_prefix(token, &dval, &consumed)) {
    return false;
  }
  float val = (float)dval;
  if (!qps_is_finite_float(val) || val < 0.0f) {
    return false;
  }

  qps_sv_t unit = {token.data + consumed, token.len - consumed};
  if (unit.len == 0) {
    return false;
  }

  float factor = 0.0f;
  if (qps_sv_eq_ci(unit, "px")) {
    factor = 1.0f;
  } else if (qps_sv_eq_ci(unit, "pt")) {
    factor = 96.0f / 72.0f;
  } else if (qps_sv_eq_ci(unit, "pc")) {
    factor = 16.0f;
  } else if (qps_sv_eq_ci(unit, "in")) {
    factor = 96.0f;
  } else if (qps_sv_eq_ci(unit, "cm")) {
    factor = 96.0f / 2.54f;
  } else if (qps_sv_eq_ci(unit, "mm")) {
    factor = 96.0f / 25.4f;
  } else if (qps_sv_eq_ci(unit, "q")) {
    factor = 96.0f / 101.6f;
  } else if (qps_sv_eq_ci(unit, "em") || qps_sv_eq_ci(unit, "rem")) {
    factor = 16.0f;
  } else if (qps_sv_eq_ci(unit, "ex") || qps_sv_eq_ci(unit, "ch")) {
    factor = 8.0f;
  } else if (unit.len == 1 && unit.data[0] == '%') {
    factor = 0.16f;
  } else {
    return false;
  }

  float px = val * factor;
  if (!qps_is_finite_float(px) || px <= 0.0f) {
    return false;
  }
  *out_px = px;
  return true;
}

static qps_sv_t next_space_delimited_token(qps_sv_t* rest) {
  *rest = qps_sv_trim(*rest);
  size_t i = 0;
  while (i < rest->len && !qps_is_css_space(rest->data[i])) {
    i++;
  }
  qps_sv_t tok = {rest->data, i};
  rest->data += i;
  rest->len -= i;
  return tok;
}

static bool parse_font_family_list(qps_sv_t input,
                                   qps_parsed_font_spec_t* spec) {
  input = qps_sv_trim(input);
  if (input.len == 0) {
    return false;
  }

  spec->family_count = 0;
  size_t pos = 0;
  size_t n = input.len;

  while (pos < n) {
    while (pos < n && qps_is_css_space(input.data[pos])) {
      pos++;
    }
    if (pos >= n || input.data[pos] == ',') {
      return false;
    }

    char name_buf[QPS_MAX_FONT_NAME_LEN];
    size_t name_len = 0;

    if (input.data[pos] == '"' || input.data[pos] == '\'') {
      char quote = input.data[pos++];
      bool closed = false;
      while (pos < n) {
        char c = input.data[pos++];
        if (c == '\\') {
          if (pos >= n) {
            return false;
          }
          char esc = input.data[pos++];
          if (name_len + 1u < QPS_MAX_FONT_NAME_LEN) {
            name_buf[name_len++] = esc;
          }
        } else if (c == quote) {
          closed = true;
          break;
        } else {
          if (name_len + 1u < QPS_MAX_FONT_NAME_LEN) {
            name_buf[name_len++] = c;
          }
        }
      }
      if (!closed) {
        return false;
      }
      qps_sv_t trimmed = qps_sv_trim(qps_sv_make(name_buf, name_len));
      if (trimmed.len == 0) {
        return false;
      }
      if (spec->family_count < QPS_MAX_FONT_FAMILIES) {
        memcpy(spec->families[spec->family_count], trimmed.data, trimmed.len);
        spec->families[spec->family_count][trimmed.len] = '\0';
        spec->family_count++;
      }

      while (pos < n && qps_is_css_space(input.data[pos])) {
        pos++;
      }
      if (pos < n) {
        if (input.data[pos] != ',') {
          return false;
        }
        pos++;
        if (pos >= n) {
          return false;
        }
      }
    } else {
      size_t start = pos;
      while (pos < n && input.data[pos] != ',') {
        if (input.data[pos] == '"' || input.data[pos] == '\'' ||
            input.data[pos] == ';') {
          return false;
        }
        pos++;
      }
      qps_sv_t raw = qps_sv_trim(qps_sv_make(input.data + start, pos - start));
      if (raw.len == 0 || is_css_wide_keyword(raw)) {
        return false;
      }
      bool prev_space = false;
      for (size_t i = 0; i < raw.len; i++) {
        char c = raw.data[i];
        if (qps_is_css_space(c)) {
          if (!prev_space) {
            if (name_len + 1u < QPS_MAX_FONT_NAME_LEN) {
              name_buf[name_len++] = ' ';
            }
            prev_space = true;
          }
        } else {
          if (name_len + 1u < QPS_MAX_FONT_NAME_LEN) {
            name_buf[name_len++] = c;
          }
          prev_space = false;
        }
      }
      if (spec->family_count < QPS_MAX_FONT_FAMILIES) {
        memcpy(spec->families[spec->family_count], name_buf, name_len);
        spec->families[spec->family_count][name_len] = '\0';
        spec->family_count++;
      }

      if (pos < n && input.data[pos] == ',') {
        pos++;
        if (pos >= n) {
          return false;
        }
      }
    }
  }

  return spec->family_count > 0;
}

bool qps_try_parse_css_font(const char* input, size_t len,
                            qps_parsed_font_spec_t* out) {
  if (input == nullptr || out == nullptr) {
    return false;
  }
  qps_sv_t rest = qps_sv_trim(qps_sv_make(input, len));
  if (rest.len == 0) {
    return false;
  }

  qps_parsed_font_spec_t spec;
  memset(&spec, 0, sizeof(spec));
  spec.style = QPS_FONT_STYLE_NORMAL;
  spec.weight = QPS_FONT_WEIGHT_NORMAL;
  spec.stretch = QPS_FONT_STRETCH_NORMAL;
  spec.small_caps = false;
  spec.size_px = 10.0f;

  bool seen_style = false;
  bool seen_variant = false;
  bool seen_weight = false;
  bool seen_stretch = false;
  bool seen_size = false;

  while (rest.len > 0) {
    qps_sv_t tok = next_space_delimited_token(&rest);
    if (tok.len == 0) {
      break;
    }

    qps_sv_t size_part = tok;
    qps_sv_t slash_part = {nullptr, 0};
    size_t slash = qps_sv_find_char(tok, '/');
    if (slash != (size_t)-1) {
      size_part = qps_sv_make(tok.data, slash);
      slash_part = qps_sv_make(tok.data + slash, tok.len - slash);
    }

    float size_px = 0.0f;
    if (try_parse_font_size_token(size_part, &size_px)) {
      spec.size_px = size_px;
      seen_size = true;

      if (slash_part.len > 0) {
        if (slash_part.len == 1) {
          qps_sv_t lh = next_space_delimited_token(&rest);
          if (lh.len == 0) {
            return false;
          }
        }
      } else {
        qps_sv_t trimmed_rest = qps_sv_trim(rest);
        if (trimmed_rest.len > 0 && trimmed_rest.data[0] == '/') {
          qps_sv_t lh_tok = next_space_delimited_token(&rest);
          if (lh_tok.len == 1) {
            qps_sv_t lh = next_space_delimited_token(&rest);
            if (lh.len == 0) {
              return false;
            }
          }
        }
      }
      break;
    }

    if (qps_sv_eq_ci(tok, "normal")) {
      continue;
    }
    if (!seen_style && qps_sv_eq_ci(tok, "italic")) {
      spec.style = QPS_FONT_STYLE_ITALIC;
      seen_style = true;
      continue;
    }
    if (!seen_style && qps_sv_eq_ci(tok, "oblique")) {
      spec.style = QPS_FONT_STYLE_OBLIQUE;
      seen_style = true;
      continue;
    }
    if (!seen_variant && qps_sv_eq_ci(tok, "small-caps")) {
      spec.small_caps = true;
      seen_variant = true;
      continue;
    }
    if (!seen_weight) {
      uint32_t w = 0;
      if (try_parse_font_weight(tok, &w)) {
        spec.weight = w;
        seen_weight = true;
        continue;
      }
    }
    if (!seen_stretch) {
      uint32_t s = 0;
      if (try_parse_font_stretch(tok, &s)) {
        spec.stretch = s;
        seen_stretch = true;
        continue;
      }
    }

    return false;
  }

  if (!seen_size) {
    return false;
  }

  if (!parse_font_family_list(rest, &spec)) {
    return false;
  }

  *out = spec;
  return true;
}

bool qps_try_parse_css_font_cstr(const char* input,
                                 qps_parsed_font_spec_t* out) {
  if (input == nullptr) {
    return false;
  }
  return qps_try_parse_css_font(input, strlen(input), out);
}

bool qps_try_parse_css_letter_spacing(const char* input, size_t len,
                                      double font_size_px, double* out_px) {
  if (input == nullptr || out_px == nullptr) {
    return false;
  }
  qps_sv_t sv = qps_sv_trim(qps_sv_make(input, len));
  if (sv.len == 0) {
    return false;
  }
  if (qps_sv_eq_ci(sv, "normal")) {
    *out_px = 0.0;
    return true;
  }

  double val = 0.0;
  size_t consumed = 0;
  if (!qps_sv_parse_double_prefix(sv, &val, &consumed)) {
    return false;
  }

  qps_sv_t unit = {sv.data + consumed, sv.len - consumed};
  if (qps_sv_eq_ci(unit, "px")) {
    *out_px = val;
    return true;
  }
  if (qps_sv_eq_ci(unit, "em") || qps_sv_eq_ci(unit, "rem")) {
    *out_px = val * font_size_px;
    return true;
  }
  if (qps_sv_eq_ci(unit, "pt")) {
    *out_px = val * (96.0 / 72.0);
    return true;
  }
  return false;
}

bool qps_try_parse_css_letter_spacing_cstr(const char* input,
                                           double font_size_px,
                                           double* out_px) {
  if (input == nullptr) {
    return false;
  }
  return qps_try_parse_css_letter_spacing(input, strlen(input), font_size_px,
                                          out_px);
}
