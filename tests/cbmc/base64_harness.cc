#include <assert.h>
#include <stdint.h>
#include <stdlib.h>

#include "libquickps/canvas/base64.h"
#include "libquickps/owned.h"

#ifdef __CPROVER__
extern "C" uint8_t nondet_uint8(void);
extern "C" size_t nondet_size_t(void);
#else
static uint8_t nondet_uint8(void) { return 0x41; }
static size_t nondet_size_t(void) { return 3; }
#endif

static void verify_heap_roundtrip(const uint8_t* input, size_t len) {
  qps::UniqueCString enc;
  if (qps::Base64Encode(input, len, enc) != qps::kOk) {
    return; /* malloc may fail */
  }

  size_t enc_len = qps::Base64EncodedLen(len);
  assert(enc[enc_len] == '\0');

  size_t dec_len = 0;
  qps::UniquePtr<uint8_t> dec;
  if (qps::Base64Decode(enc.get(), enc_len, dec, dec_len) != qps::kOk) {
    return; /* empty input or malloc may fail */
  }

  assert(dec_len == len);
  for (size_t i = 0; i < len; i++) {
    assert(dec[i] == input[i]);
  }
}

int main(void) {
  static const size_t kMaxIn = 6;
  uint8_t input[kMaxIn];
  size_t len = nondet_size_t();
#ifdef __CPROVER__
  __CPROVER_assume(len <= kMaxIn);
#else
  if (len > kMaxIn) len = kMaxIn;
#endif
  for (size_t i = 0; i < kMaxIn; i++) {
    input[i] = nondet_uint8();
  }

  /* Verify encode + decode round-trip and buffer bounds. */
  char encoded[16];
  size_t enc_len = qps::Base64EncodeBuf(input, len, encoded, sizeof(encoded));
  assert(enc_len == qps::Base64EncodedLen(len));
  assert(enc_len < sizeof(encoded));
  assert(encoded[enc_len] == '\0');

  uint8_t decoded[kMaxIn];
  size_t dec_len =
      qps::Base64DecodeBuf(encoded, enc_len, decoded, sizeof(decoded));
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
  size_t n = qps::Base64DecodeBuf(raw, raw_len, out_small, sizeof(out_small));
  assert(n <= sizeof(out_small));

  return 0;
}
