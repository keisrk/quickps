#ifndef QUICKPS_CANVAS_BASE64_H_
#define QUICKPS_CANVAS_BASE64_H_

#include <stddef.h>
#include <stdint.h>

namespace qps {

// Returns required output buffer size (excluding NUL), or 0 on overflow.
size_t Base64EncodedLen(size_t input_len);

// Encodes `data[0..len)` into `out[0..out_cap)` and NUL-terminates.
// Returns number of bytes written (excluding NUL), or 0 on error/insufficient
// capacity (when len > 0).
size_t Base64EncodeBuf(const uint8_t* data, size_t len, char* out,
                       size_t out_cap);

// Allocates and returns a NUL-terminated base64 string (caller frees).
char* Base64Encode(const uint8_t* data, size_t len);

// Decodes `in[0..in_len)` into `out[0..out_cap)`.
// Returns number of decoded bytes written.
size_t Base64DecodeBuf(const char* in, size_t in_len, uint8_t* out,
                       size_t out_cap);

// Allocates and returns decoded bytes (caller frees). Sets *out_len.
uint8_t* Base64Decode(const char* in, size_t in_len, size_t* out_len);

}  // namespace qps

#endif  // QUICKPS_CANVAS_BASE64_H_
