#include <assert.h>
#include <libquickps/canvas/base64.h>
#include <stdint.h>
#include <stdlib.h>

#ifdef __CPROVER__
extern uint8_t nondet_uint8(void);
extern size_t nondet_size_t(void);
#else
static uint8_t nondet_uint8(void) { return 0x41; }
static size_t nondet_size_t(void) { return 3; }
#endif

static void verify_heap_roundtrip(const uint8_t *input, size_t len) {
  char *enc = NULL;
  uint8_t *dec = NULL;

  enc = qps_base64_encode(input, len);
  if (enc == NULL) {
    goto cleanup; /* malloc may fail */
  }

  size_t enc_len = qps_base64_encoded_len(len);
  assert(enc[enc_len] == '\0');

  size_t dec_len = 0;
  dec = qps_base64_decode(enc, enc_len, &dec_len);
  if (dec == NULL) {
    goto cleanup; /* empty input or malloc may fail */
  }

  assert(dec_len == len);
  for (size_t i = 0; i < len; i++) {
    assert(dec[i] == input[i]);
  }

cleanup:
  free(dec);
  free(enc);
}

int main(void) {
  enum { MAX_IN = 6 };
  uint8_t input[MAX_IN];
  size_t len = nondet_size_t();
#ifdef __CPROVER__
  __CPROVER_assume(len <= MAX_IN);
#else
  if (len > MAX_IN) len = MAX_IN;
#endif
  for (size_t i = 0; i < MAX_IN; i++) {
    input[i] = nondet_uint8();
  }

  /* Verify encode + decode round-trip and buffer bounds. */
  char encoded[16];
  size_t enc_len = qps_base64_encode_buf(input, len, encoded, sizeof(encoded));
  assert(enc_len == qps_base64_encoded_len(len));
  assert(enc_len < sizeof(encoded));
  assert(encoded[enc_len] == '\0');

  uint8_t decoded[MAX_IN];
  size_t dec_len =
      qps_base64_decode_buf(encoded, enc_len, decoded, sizeof(decoded));
  assert(dec_len == len);
  for (size_t i = 0; i < len; i++) {
    assert(decoded[i] == input[i]);
  }

  /* Verify heap-allocating encode/decode with goto cleanup under OOM. */
  verify_heap_roundtrip(input, len);

  /* Verify decode on arbitrary nondeterministic bytes never overflows out. */
  char raw[8];
  size_t raw_len = nondet_size_t();
#ifdef __CPROVER__
  __CPROVER_assume(raw_len <= sizeof(raw));
#else
  if (raw_len > sizeof(raw)) raw_len = sizeof(raw);
#endif
  for (size_t i = 0; i < sizeof(raw); i++) {
    raw[i] = (char)nondet_uint8();
  }
  uint8_t out_small[4];
  size_t n = qps_base64_decode_buf(raw, raw_len, out_small, sizeof(out_small));
  assert(n <= sizeof(out_small));

  return 0;
}
