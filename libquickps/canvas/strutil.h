#ifndef QUICKPS_CANVAS_STRUTIL_H_
#define QUICKPS_CANVAS_STRUTIL_H_

#ifndef __CPROVER__
#include <math.h>
#endif
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

static inline bool qps_is_finite_double(double v) {
#ifdef __CPROVER__
  return __CPROVER_isfinited(v);
#else
  return isfinite(v);
#endif
}

static inline bool qps_is_finite_float(float v) {
#ifdef __CPROVER__
  return __CPROVER_isfinitef(v);
#else
  return isfinite(v);
#endif
}

typedef struct {
  const char* data;
  size_t len;
} qps_sv_t;

static inline qps_sv_t qps_sv_make(const char* data, size_t len) {
  qps_sv_t sv = {data, len};
  return sv;
}

static inline bool qps_is_css_space(char c) {
  return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f';
}

static inline char qps_tolower_ascii(char c) {
  return (c >= 'A' && c <= 'Z') ? (char)(c - 'A' + 'a') : c;
}

static inline bool qps_is_ascii_alnum(char c) {
  return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
         (c >= '0' && c <= '9');
}

static inline qps_sv_t qps_sv_trim(qps_sv_t sv) {
  while (sv.len > 0 && qps_is_css_space(sv.data[0])) {
    sv.data++;
    sv.len--;
  }
  while (sv.len > 0 && qps_is_css_space(sv.data[sv.len - 1])) {
    sv.len--;
  }
  return sv;
}

static inline bool qps_sv_eq_ci(qps_sv_t a, const char* lit) {
  size_t i = 0;
  while (i < a.len && lit[i] != '\0') {
    if (qps_tolower_ascii(a.data[i]) != qps_tolower_ascii(lit[i])) {
      return false;
    }
    i++;
  }
  return i == a.len && lit[i] == '\0';
}

static inline size_t qps_sv_find_char(qps_sv_t sv, char ch) {
  for (size_t i = 0; i < sv.len; i++) {
    if (sv.data[i] == ch) {
      return i;
    }
  }
  return (size_t)-1;
}

/* Locale-independent decimal floating-point prefix parser.
 * Parses [+|-]digits[.digits][e|E[+|-]digits] (no leading whitespace).
 * Sets *out_val and *out_consumed. Returns true iff a finite number was parsed.
 */
static inline bool qps_sv_parse_double_prefix(qps_sv_t sv, double* out_val,
                                              size_t* out_consumed) {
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
    val = val * 10.0 + (double)(sv.data[i] - '0');
    i++;
  }

  if (i < sv.len && sv.data[i] == '.') {
    i++;
    double frac_scale = 0.1;
    while (i < sv.len && sv.data[i] >= '0' && sv.data[i] <= '9') {
      has_digits = true;
      val += (double)(sv.data[i] - '0') * frac_scale;
      frac_scale *= 0.1;
      i++;
    }
  }

  if (!has_digits) {
    return false;
  }

  /* Optional exponent */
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
          return false; /* overflow to infinity */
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
  if (!qps_is_finite_double(val)) {
    return false;
  }
  *out_val = val;
  *out_consumed = i;
  return true;
}

static inline bool qps_sv_parse_u32_exact(qps_sv_t sv, uint32_t* out_val) {
  if (sv.len == 0) {
    return false;
  }
  uint32_t v = 0;
  for (size_t i = 0; i < sv.len; i++) {
    char c = sv.data[i];
    if (c < '0' || c > '9') {
      return false;
    }
    uint32_t d = (uint32_t)(c - '0');
    if (v > (UINT32_MAX - d) / 10u) {
      return false;
    }
    v = v * 10u + d;
  }
  *out_val = v;
  return true;
}

#endif /* QUICKPS_CANVAS_STRUTIL_H_ */
