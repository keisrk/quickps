#include <assert.h>
#include <stdint.h>

#include "libquickps/canvas/font_parse.h"

#ifdef __CPROVER__
extern "C" char nondet_char(void);
#else
static char nondet_char(void) { return 'a'; }
#endif

int main(void) {
  /* Verify CSS font shorthand parser on concrete keyword size followed by
   * arbitrary nondeterministic family-list bytes (quotes, escapes, commas,
   * whitespace, wide keywords). */
  static const size_t kPrefixLen = 6;
  static const size_t kMaxLen = 10;
  char buf[kMaxLen];
  buf[0] = 's';
  buf[1] = 'm';
  buf[2] = 'a';
  buf[3] = 'l';
  buf[4] = 'l';
  buf[5] = ' ';
  for (size_t i = kPrefixLen; i < kMaxLen; i++) {
    buf[i] = nondet_char();
  }

  qps_parsed_font_spec_t spec;
  if (qps_try_parse_css_font(buf, kMaxLen, &spec)) {
    assert(spec.size_px > 0.0f);
    assert(spec.family_count >= 1u &&
           spec.family_count <= QPS_MAX_FONT_FAMILIES);
    assert(spec.weight >= 1u && spec.weight <= 1000u);
  }

  return 0;
}
