#include "libquickps/canvas/base64.h"

#include <stdlib.h>

static const char kBase64Chars[65] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

size_t qps_base64_encoded_len(size_t input_len) {
  if (input_len == 0) {
    return 0;
  }
  if (input_len > (SIZE_MAX - 2u) / 4u * 3u) {
    return 0;
  }
  return ((input_len + 2u) / 3u) * 4u;
}

size_t qps_base64_encode_buf(const uint8_t* data, size_t len, char* out,
                             size_t out_cap) {
  if (out == nullptr || out_cap == 0) {
    return 0;
  }
  if (len == 0) {
    out[0] = '\0';
    return 0;
  }
  if (data == nullptr) {
    out[0] = '\0';
    return 0;
  }

  size_t needed = qps_base64_encoded_len(len);
  if (needed == 0 || needed >= out_cap) {
    out[0] = '\0';
    return 0;
  }

  size_t o = 0;
  for (size_t i = 0; i < len; i += 3u) {
    uint32_t val = ((uint32_t)data[i]) << 16;
    if (i + 1u < len) {
      val |= ((uint32_t)data[i + 1u]) << 8;
    }
    if (i + 2u < len) {
      val |= (uint32_t)data[i + 2u];
    }

    out[o++] = kBase64Chars[(val >> 18) & 0x3Fu];
    out[o++] = kBase64Chars[(val >> 12) & 0x3Fu];
    out[o++] = (i + 1u < len) ? kBase64Chars[(val >> 6) & 0x3Fu] : '=';
    out[o++] = (i + 2u < len) ? kBase64Chars[val & 0x3Fu] : '=';
  }
  out[o] = '\0';
  return o;
}

char* qps_base64_encode(const uint8_t* data, size_t len) {
  size_t enc_len = qps_base64_encoded_len(len);
  if (len > 0 && enc_len == 0) {
    return nullptr;
  }
  if (enc_len == SIZE_MAX) {
    return nullptr;
  }
  char* out = (char*)malloc(enc_len + 1u);
  if (out == nullptr) {
    return nullptr;
  }
  qps_base64_encode_buf(data, len, out, enc_len + 1u);
  return out;
}

static int base64_char_value(unsigned char c) {
  if (c >= 'A' && c <= 'Z') {
    return (int)(c - 'A');
  }
  if (c >= 'a' && c <= 'z') {
    return (int)(c - 'a' + 26);
  }
  if (c >= '0' && c <= '9') {
    return (int)(c - '0' + 52);
  }
  if (c == '+') {
    return 62;
  }
  if (c == '/') {
    return 63;
  }
  return -1;
}

size_t qps_base64_decode_buf(const char* in, size_t in_len, uint8_t* out,
                             size_t out_cap) {
  if (in == nullptr || out == nullptr || in_len == 0 || out_cap == 0) {
    return 0;
  }

  uint32_t val = 0;
  int valb = -8;
  size_t o = 0;

  for (size_t i = 0; i < in_len; i++) {
    unsigned char c = (unsigned char)in[i];
    int d = base64_char_value(c);
    if (d < 0) {
      if (c == '=') {
        break;
      }
      continue;
    }
    val = (val << 6) | (uint32_t)d;
    valb += 6;
    if (valb >= 0) {
      if (o >= out_cap) {
        break;
      }
      out[o++] = (uint8_t)((val >> valb) & 0xFFu);
      valb -= 8;
    }
  }
  return o;
}

uint8_t* qps_base64_decode(const char* in, size_t in_len, size_t* out_len) {
  if (out_len != nullptr) {
    *out_len = 0;
  }
  if (in == nullptr || in_len == 0) {
    return nullptr;
  }
  size_t max_out = (in_len / 4u) * 3u + 3u;
  uint8_t* out = (uint8_t*)malloc(max_out);
  if (out == nullptr) {
    return nullptr;
  }
  size_t n = qps_base64_decode_buf(in, in_len, out, max_out);
  if (out_len != nullptr) {
    *out_len = n;
  }
  return out;
}
