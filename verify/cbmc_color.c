#include <assert.h>
#include <libquickps/canvas/color.h>
#include <stdint.h>

#ifdef __CPROVER__
extern char nondet_char(void);
extern size_t nondet_size_t(void);
#else
static char nondet_char(void) { return 'a'; }
static size_t nondet_size_t(void) { return 7; }
#endif

int main(void) {
  /* Verify hex color parsing (#rgb, #rgba, #rrggbb, #rrggbbaa) for all
   * arbitrary byte payloads and lengths up to 9. */
  enum { MAX_LEN = 9 };
  char buf[MAX_LEN];
  size_t len = nondet_size_t();
#ifdef __CPROVER__
  __CPROVER_assume(len >= 1 && len <= MAX_LEN);
#else
  if (len < 1 || len > MAX_LEN) len = 7;
#endif
  buf[0] = '#';
  for (size_t i = 1; i < MAX_LEN; i++) {
    buf[i] = nondet_char();
  }

  qps_color_t c;
  if (qps_color_try_parse(buf, len, &c)) {
    assert(c.r >= 0.0f && c.r <= 1.0f);
    assert(c.g >= 0.0f && c.g <= 1.0f);
    assert(c.b >= 0.0f && c.b <= 1.0f);
    assert(c.a >= 0.0f && c.a <= 1.0f);
  }

  return 0;
}
