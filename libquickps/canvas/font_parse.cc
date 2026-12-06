#include "libquickps/canvas/font_parse.h"

#include <string.h>

#include "libquickps/canvas/strutil.h"

namespace qps {

void InitDefaultFontSpec(ParsedFontSpec* spec) {
  memset(spec, 0, sizeof(*spec));
  spec->style = kFontStyleNormal;
  spec->weight = kFontWeightNormal;
  spec->stretch = kFontStretchNormal;
  spec->small_caps = false;
  spec->size_px = 10.0f;
  spec->family_count = 1;
  memcpy(spec->families[0], "sans-serif", sizeof("sans-serif"));
}

namespace font_parse_detail {

bool is_css_wide_keyword(StringView name) {
  return EqualsIgnoreCase(name, "inherit") ||
         EqualsIgnoreCase(name, "initial") || EqualsIgnoreCase(name, "unset") ||
         EqualsIgnoreCase(name, "revert") || EqualsIgnoreCase(name, "default");
}

bool try_parse_font_stretch(StringView token, uint32_t* out) {
  if (EqualsIgnoreCase(token, "ultra-condensed")) {
    *out = kFontStretchUltraCondensed;
    return true;
  }
  if (EqualsIgnoreCase(token, "extra-condensed")) {
    *out = kFontStretchExtraCondensed;
    return true;
  }
  if (EqualsIgnoreCase(token, "condensed")) {
    *out = kFontStretchCondensed;
    return true;
  }
  if (EqualsIgnoreCase(token, "semi-condensed")) {
    *out = kFontStretchSemiCondensed;
    return true;
  }
  if (EqualsIgnoreCase(token, "semi-expanded")) {
    *out = kFontStretchSemiExpanded;
    return true;
  }
  if (EqualsIgnoreCase(token, "expanded")) {
    *out = kFontStretchExpanded;
    return true;
  }
  if (EqualsIgnoreCase(token, "extra-expanded")) {
    *out = kFontStretchExtraExpanded;
    return true;
  }
  if (EqualsIgnoreCase(token, "ultra-expanded")) {
    *out = kFontStretchUltraExpanded;
    return true;
  }
  return false;
}

bool try_parse_font_weight(StringView token, uint32_t* out) {
  if (EqualsIgnoreCase(token, "bold") || EqualsIgnoreCase(token, "bolder")) {
    *out = kFontWeightBold;
    return true;
  }
  if (EqualsIgnoreCase(token, "lighter")) {
    *out = kFontWeightLight;
    return true;
  }
  uint32_t weight = 0;
  if (ParseU32Exact(token, &weight) && weight >= 1u && weight <= 1000u) {
    *out = weight;
    return true;
  }
  return false;
}

bool try_parse_font_size_token(StringView token, float* out_px) {
  if (EqualsIgnoreCase(token, "xx-small")) {
    *out_px = 9.0f;
    return true;
  }
  if (EqualsIgnoreCase(token, "x-small")) {
    *out_px = 10.0f;
    return true;
  }
  if (EqualsIgnoreCase(token, "small")) {
    *out_px = 13.0f;
    return true;
  }
  if (EqualsIgnoreCase(token, "medium")) {
    *out_px = 16.0f;
    return true;
  }
  if (EqualsIgnoreCase(token, "large")) {
    *out_px = 18.0f;
    return true;
  }
  if (EqualsIgnoreCase(token, "x-large")) {
    *out_px = 24.0f;
    return true;
  }
  if (EqualsIgnoreCase(token, "xx-large")) {
    *out_px = 32.0f;
    return true;
  }
  if (EqualsIgnoreCase(token, "xxx-large")) {
    *out_px = 48.0f;
    return true;
  }
  if (EqualsIgnoreCase(token, "smaller")) {
    *out_px = 13.0f;
    return true;
  }
  if (EqualsIgnoreCase(token, "larger")) {
    *out_px = 19.0f;
    return true;
  }

  if (token.len == 0) {
    return false;
  }

  double dval = 0.0;
  size_t consumed = 0;
  if (!ParseDoublePrefix(token, &dval, &consumed)) {
    return false;
  }
  float val = static_cast<float>(dval);
  if (!IsFiniteFloat(val) || val < 0.0f) {
    return false;
  }

  StringView unit = {token.data + consumed, token.len - consumed};
  if (unit.len == 0) {
    return false;
  }

  float factor = 0.0f;
  if (EqualsIgnoreCase(unit, "px")) {
    factor = 1.0f;
  } else if (EqualsIgnoreCase(unit, "pt")) {
    factor = 96.0f / 72.0f;
  } else if (EqualsIgnoreCase(unit, "pc") || EqualsIgnoreCase(unit, "em") ||
             EqualsIgnoreCase(unit, "rem")) {
    factor = 16.0f;
  } else if (EqualsIgnoreCase(unit, "in")) {
    factor = 96.0f;
  } else if (EqualsIgnoreCase(unit, "cm")) {
    factor = 96.0f / 2.54f;
  } else if (EqualsIgnoreCase(unit, "mm")) {
    factor = 96.0f / 25.4f;
  } else if (EqualsIgnoreCase(unit, "q")) {
    factor = 96.0f / 101.6f;
  } else if (EqualsIgnoreCase(unit, "ex") || EqualsIgnoreCase(unit, "ch")) {
    factor = 8.0f;
  } else if (unit.len == 1 && unit.data[0] == '%') {
    factor = 0.16f;
  } else {
    return false;
  }

  float px = val * factor;
  if (!IsFiniteFloat(px) || px <= 0.0f) {
    return false;
  }
  *out_px = px;
  return true;
}

StringView next_space_delimited_token(StringView* rest) {
  *rest = Trim(*rest);
  size_t i = 0;
  while (i < rest->len && !IsCssSpace(rest->data[i])) {
    i++;
  }
  StringView tok = {rest->data, i};
  rest->data += i;
  rest->len -= i;
  return tok;
}

bool parse_font_family_list(StringView input, ParsedFontSpec* spec) {
  input = Trim(input);
  if (input.len == 0) {
    return false;
  }

  spec->family_count = 0;
  size_t pos = 0;
  size_t n = input.len;

  while (pos < n) {
    while (pos < n && IsCssSpace(input.data[pos])) {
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
      StringView trimmed = Trim(MakeStringView(name_buf, name_len));
      if (trimmed.len == 0) {
        return false;
      }
      if (spec->family_count < QPS_MAX_FONT_FAMILIES) {
        memcpy(spec->families[spec->family_count], trimmed.data, trimmed.len);
        spec->families[spec->family_count][trimmed.len] = '\0';
        spec->family_count++;
      }

      while (pos < n && IsCssSpace(input.data[pos])) {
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
      StringView raw = Trim(MakeStringView(input.data + start, pos - start));
      if (raw.len == 0 || is_css_wide_keyword(raw)) {
        return false;
      }
      bool prev_space = false;
      for (size_t i = 0; i < raw.len; i++) {
        char c = raw.data[i];
        if (IsCssSpace(c)) {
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

}  // namespace font_parse_detail

bool TryParseCssFont(const char* input, size_t len, ParsedFontSpec* out) {
  if (input == nullptr || out == nullptr) {
    return false;
  }
  StringView rest = Trim(MakeStringView(input, len));
  if (rest.len == 0) {
    return false;
  }

  ParsedFontSpec spec;
  memset(&spec, 0, sizeof(spec));
  spec.style = kFontStyleNormal;
  spec.weight = kFontWeightNormal;
  spec.stretch = kFontStretchNormal;
  spec.small_caps = false;
  spec.size_px = 10.0f;

  bool seen_style = false;
  bool seen_variant = false;
  bool seen_weight = false;
  bool seen_stretch = false;
  bool seen_size = false;

  while (rest.len > 0) {
    StringView tok = font_parse_detail::next_space_delimited_token(&rest);
    if (tok.len == 0) {
      break;
    }

    StringView size_part = tok;
    StringView slash_part = {nullptr, 0};
    size_t slash = FindChar(tok, '/');
    if (slash != static_cast<size_t>(-1)) {
      size_part = MakeStringView(tok.data, slash);
      slash_part = MakeStringView(tok.data + slash, tok.len - slash);
    }

    float size_px = 0.0f;
    if (font_parse_detail::try_parse_font_size_token(size_part, &size_px)) {
      spec.size_px = size_px;
      seen_size = true;

      if (slash_part.len > 0) {
        if (slash_part.len == 1) {
          StringView lh = font_parse_detail::next_space_delimited_token(&rest);
          if (lh.len == 0) {
            return false;
          }
        }
      } else {
        StringView trimmed_rest = Trim(rest);
        if (trimmed_rest.len > 0 && trimmed_rest.data[0] == '/') {
          StringView lh_tok =
              font_parse_detail::next_space_delimited_token(&rest);
          if (lh_tok.len == 1) {
            StringView lh =
                font_parse_detail::next_space_delimited_token(&rest);
            if (lh.len == 0) {
              return false;
            }
          }
        }
      }
      break;
    }

    if (EqualsIgnoreCase(tok, "normal")) {
      continue;
    }
    if (!seen_style && EqualsIgnoreCase(tok, "italic")) {
      spec.style = kFontStyleItalic;
      seen_style = true;
      continue;
    }
    if (!seen_style && EqualsIgnoreCase(tok, "oblique")) {
      spec.style = kFontStyleOblique;
      seen_style = true;
      continue;
    }
    if (!seen_variant && EqualsIgnoreCase(tok, "small-caps")) {
      spec.small_caps = true;
      seen_variant = true;
      continue;
    }
    if (!seen_weight) {
      uint32_t w = 0;
      if (font_parse_detail::try_parse_font_weight(tok, &w)) {
        spec.weight = w;
        seen_weight = true;
        continue;
      }
    }
    if (!seen_stretch) {
      uint32_t s = 0;
      if (font_parse_detail::try_parse_font_stretch(tok, &s)) {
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

  if (!font_parse_detail::parse_font_family_list(rest, &spec)) {
    return false;
  }

  *out = spec;
  return true;
}

bool TryParseCssFontCstr(const char* input, ParsedFontSpec* out) {
  if (input == nullptr) {
    return false;
  }
  return TryParseCssFont(input, strlen(input), out);
}

bool TryParseCssLetterSpacing(const char* input, size_t len,
                              double font_size_px, double* out_px) {
  if (input == nullptr || out_px == nullptr) {
    return false;
  }
  StringView sv = Trim(MakeStringView(input, len));
  if (sv.len == 0) {
    return false;
  }
  if (EqualsIgnoreCase(sv, "normal")) {
    *out_px = 0.0;
    return true;
  }

  double val = 0.0;
  size_t consumed = 0;
  if (!ParseDoublePrefix(sv, &val, &consumed)) {
    return false;
  }

  StringView unit = {sv.data + consumed, sv.len - consumed};
  if (EqualsIgnoreCase(unit, "px")) {
    *out_px = val;
    return true;
  }
  if (EqualsIgnoreCase(unit, "em") || EqualsIgnoreCase(unit, "rem")) {
    *out_px = val * font_size_px;
    return true;
  }
  if (EqualsIgnoreCase(unit, "pt")) {
    *out_px = val * (96.0 / 72.0);
    return true;
  }
  return false;
}

bool TryParseCssLetterSpacingCstr(const char* input, double font_size_px,
                                  double* out_px) {
  if (input == nullptr) {
    return false;
  }
  return TryParseCssLetterSpacing(input, strlen(input), font_size_px, out_px);
}

}  // namespace qps
