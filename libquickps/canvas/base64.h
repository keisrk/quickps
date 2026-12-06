#ifndef QUICKPS_CANVAS_BASE64_H_
#define QUICKPS_CANVAS_BASE64_H_

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Returns required output buffer size (excluding NUL), or 0 on overflow. */
size_t qps_base64_encoded_len(size_t input_len);

/* Encodes `data[0..len)` into `out[0..out_cap)` and NUL-terminates.
 * Returns number of bytes written (excluding NUL), or 0 on error/insufficient
 * capacity (when len > 0). */
size_t qps_base64_encode_buf(const uint8_t* data, size_t len, char* out,
                             size_t out_cap);

/* Allocates and returns a NUL-terminated base64 string (caller frees). */
char* qps_base64_encode(const uint8_t* data, size_t len);

/* Decodes `in[0..in_len)` into `out[0..out_cap)`.
 * Returns number of decoded bytes written. */
size_t qps_base64_decode_buf(const char* in, size_t in_len, uint8_t* out,
                             size_t out_cap);

/* Allocates and returns decoded bytes (caller frees). Sets *out_len. */
uint8_t* qps_base64_decode(const char* in, size_t in_len, size_t* out_len);

#ifdef __cplusplus
}
#endif

#endif /* QUICKPS_CANVAS_BASE64_H_ */
