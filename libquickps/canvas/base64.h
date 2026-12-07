#ifndef QUICKPS_CANVAS_BASE64_H_
#define QUICKPS_CANVAS_BASE64_H_

#include <stddef.h>
#include <stdint.h>

#include "libquickps/owned.h"
#include "libquickps/status.h"

namespace qps {

// Returns required output buffer size (excluding NUL), or 0 on overflow.
size_t Base64EncodedLen(size_t input_len);

// Encodes `data[0..len)` into `out[0..out_cap)` and NUL-terminates.
// Returns number of bytes written (excluding NUL), or 0 on error/insufficient
// capacity (when len > 0).
size_t Base64EncodeBuf(const uint8_t* QPS_NULLABLE data, size_t len,
                       char* QPS_NULLABLE out, size_t out_cap);

// Allocates a NUL-terminated base64 string into `out`.
QPS_NODISCARD Status Base64Encode(const uint8_t* QPS_NULLABLE data, size_t len,
                                  UniqueCString& out);

// Decodes `in[0..in_len)` into `out[0..out_cap)`.
// Returns number of decoded bytes written.
size_t Base64DecodeBuf(const char* QPS_NULLABLE in, size_t in_len,
                       uint8_t* QPS_NULLABLE out, size_t out_cap);

// Allocates decoded bytes into `out` and sets `out_len`.
QPS_NODISCARD Status Base64Decode(const char* QPS_NULLABLE in, size_t in_len,
                                  UniquePtr<uint8_t>& out, size_t& out_len);

}  // namespace qps

#endif  // QUICKPS_CANVAS_BASE64_H_
