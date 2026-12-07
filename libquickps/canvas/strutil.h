#ifndef QUICKPS_CANVAS_STRUTIL_H_
#define QUICKPS_CANVAS_STRUTIL_H_

#ifndef __CPROVER__
#include <math.h>
#endif
#include <stddef.h>
#include <stdint.h>

#include "libquickps/status.h"

namespace qps {

inline bool IsFiniteDouble(double v) {
#ifdef __CPROVER__
  return __CPROVER_isfinited(v);
#else
  return isfinite(v);
#endif
}

inline bool IsFiniteFloat(float v) {
#ifdef __CPROVER__
  return __CPROVER_isfinitef(v);
#else
  return isfinite(v);
#endif
}

struct StringView {
  const char* QPS_NULLABLE data;
  size_t len;
};

inline StringView MakeStringView(const char* QPS_NULLABLE data, size_t len) {
  StringView sv = {data, len};
  return sv;
}

inline bool IsCssSpace(char c) {
  return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
}

inline char ToLowerAscii(char c) {
  return (c >= 'A' && c <= 'Z') ? static_cast<char>(c - 'A' + 'a') : c;
}

inline bool IsAsciiAlnum(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
         (c >= '0' && c <= '9');
}

inline StringView Trim(StringView sv) {
  while (sv.len > 0 && IsCssSpace(sv.data[0])) {
    sv.data++;
    sv.len--;
  }
  while (sv.len > 0 && IsCssSpace(sv.data[sv.len - 1])) {
    sv.len--;
  }
  return sv;
}

inline bool EqualsIgnoreCase(StringView a, const char* QPS_NONNULL lit) {
  size_t i = 0;
  while (i < a.len && lit[i] != '\0') {
    if (ToLowerAscii(a.data[i]) != ToLowerAscii(lit[i])) {
      return false;
    }
    i++;
  }
  return i == a.len && lit[i] == '\0';
}

inline size_t FindChar(StringView sv, char ch) {
  for (size_t i = 0; i < sv.len; i++) {
    if (sv.data[i] == ch) {
      return i;
    }
  }
  return static_cast<size_t>(-1);
}

// Locale-independent decimal floating-point prefix parser.
// Parses [+|-]digits[.digits][e|E[+|-]digits] (no leading whitespace).
// Sets out_val and out_consumed. Returns true iff a finite number was parsed.
inline bool ParseDoublePrefix(StringView sv, double& out_val,
                              size_t& out_consumed) {
  size_t i = 0;
  if (sv.len == 0) {
    return false;
  }

  bool neg = false;
  if (sv.data[i] == '+') {
    i++;
    if (i >= sv.len || sv.data[i] == '+' || sv.data[i] == '-') {
      return false;
    }
  } else if (sv.data[i] == '-') {
    neg = true;
    i++;
    if (i >= sv.len || sv.data[i] == '+' || sv.data[i] == '-') {
      return false;
    }
  }

  double val = 0.0;
  bool has_digits = false;
  while (i < sv.len && sv.data[i] >= '0' && sv.data[i] <= '9') {
    has_digits = true;
    val = val * 10.0 + static_cast<double>(sv.data[i] - '0');
    i++;
  }

  if (i < sv.len && sv.data[i] == '.') {
    i++;
    double frac_scale = 0.1;
    while (i < sv.len && sv.data[i] >= '0' && sv.data[i] <= '9') {
      has_digits = true;
      val += static_cast<double>(sv.data[i] - '0') * frac_scale;
      frac_scale *= 0.1;
      i++;
    }
  }

  if (!has_digits) {
    return false;
  }

  // Optional exponent.
  if (i < sv.len && (sv.data[i] == 'e' || sv.data[i] == 'E')) {
    size_t exp_start = i;
    i++;
    bool exp_neg = false;
    if (i < sv.len && (sv.data[i] == '+' || sv.data[i] == '-')) {
      exp_neg = (sv.data[i] == '-');
      i++;
    }
    int exp_val = 0;
    bool has_exp_digits = false;
    while (i < sv.len && sv.data[i] >= '0' && sv.data[i] <= '9') {
      has_exp_digits = true;
      if (exp_val < 1000) {
        exp_val = exp_val * 10 + (sv.data[i] - '0');
      }
      i++;
    }
    if (!has_exp_digits) {
      i = exp_start;
    } else {
      double p = 1.0;
      double base = 10.0;
      int e = exp_val;
      if (e > 308) {
        if (exp_neg) {
          val = 0.0;
        } else {
          return false;  // overflow to infinity
        }
      } else {
        while (e > 0) {
          if (e & 1) {
            p *= base;
          }
          base *= base;
          e >>= 1;
        }
        val = exp_neg ? (val / p) : (val * p);
      }
    }
  }

  if (neg) {
    val = -val;
  }
  if (!IsFiniteDouble(val)) {
    return false;
  }
  out_val = val;
  out_consumed = i;
  return true;
}

inline bool ParseU32Exact(StringView sv, uint32_t& out_val) {
  if (sv.len == 0) {
    return false;
  }
  uint32_t v = 0;
  for (size_t i = 0; i < sv.len; i++) {
    char c = sv.data[i];
    if (c < '0' || c > '9') {
      return false;
    }
    uint32_t d = static_cast<uint32_t>(c - '0');
    if (v > (UINT32_MAX - d) / 10u) {
      return false;
    }
    v = v * 10u + d;
  }
  out_val = v;
  return true;
}

}  // namespace qps

#endif  // QUICKPS_CANVAS_STRUTIL_H_
