#ifndef QUICKPS_CANVAS_BASE64_H_
#define QUICKPS_CANVAS_BASE64_H_

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>

#include "libquickps/status.h"

namespace qps {

class Base64Text {
  char* QPS_NULLABLE ptr_;
  size_t len_;

 public:
  Base64Text() : ptr_(nullptr), len_(0) {}
  Base64Text(char* QPS_NULLABLE p, size_t len) : ptr_(p), len_(len) {}
  ~Base64Text() { free(ptr_); }
  Base64Text(const Base64Text&) = delete;
  Base64Text& operator=(const Base64Text&) = delete;

  char* QPS_NULLABLE data() const { return ptr_; }
  const char* QPS_NULLABLE c_str() const { return ptr_; }
  size_t size() const { return len_; }
  bool ok() const { return ptr_ != nullptr; }
  char& operator[](size_t i) const { return ptr_[i]; }

  void reset(char* QPS_NULLABLE p = nullptr, size_t len = 0) {
    if (ptr_ != p) {
      free(ptr_);
      ptr_ = p;
    }
    len_ = p != nullptr ? len : 0;
  }

  void swap(Base64Text& other) {
    char* tmp_p = ptr_;
    ptr_ = other.ptr_;
    other.ptr_ = tmp_p;
    size_t tmp_l = len_;
    len_ = other.len_;
    other.len_ = tmp_l;
  }
};

class Base64Bytes {
  uint8_t* QPS_NULLABLE data_;
  size_t len_;

 public:
  Base64Bytes() : data_(nullptr), len_(0) {}
  Base64Bytes(uint8_t* QPS_NULLABLE p, size_t len) : data_(p), len_(len) {}
  ~Base64Bytes() { free(data_); }
  Base64Bytes(const Base64Bytes&) = delete;
  Base64Bytes& operator=(const Base64Bytes&) = delete;

  uint8_t* QPS_NULLABLE data() const { return data_; }
  size_t size() const { return len_; }
  bool ok() const { return data_ != nullptr; }
  uint8_t& operator[](size_t i) const { return data_[i]; }

  void reset(uint8_t* QPS_NULLABLE p = nullptr, size_t len = 0) {
    if (data_ != p) {
      free(data_);
      data_ = p;
    }
    len_ = p != nullptr ? len : 0;
  }

  void swap(Base64Bytes& other) {
    uint8_t* tmp_p = data_;
    data_ = other.data_;
    other.data_ = tmp_p;
    size_t tmp_l = len_;
    len_ = other.len_;
    other.len_ = tmp_l;
  }
};

// Returns required output buffer size (excluding NUL), or 0 on overflow.
size_t Base64EncodedLen(size_t input_len);

// Encodes `data[0..len)` into `out[0..out_cap)` and NUL-terminates.
// Returns number of bytes written (excluding NUL), or 0 on error/insufficient
// capacity (when len > 0).
size_t Base64EncodeBuf(const uint8_t* QPS_NULLABLE data, size_t len,
                       char* QPS_NULLABLE out, size_t out_cap);

// Allocates a NUL-terminated base64 string into `out`.
QPS_NODISCARD Status Base64Encode(const uint8_t* QPS_NULLABLE data, size_t len,
                                  Base64Text& out);

// Decodes `in[0..in_len)` into `out[0..out_cap)`.
// Returns number of decoded bytes written.
size_t Base64DecodeBuf(const char* QPS_NULLABLE in, size_t in_len,
                       uint8_t* QPS_NULLABLE out, size_t out_cap);

// Allocates decoded bytes into `out`.
QPS_NODISCARD Status Base64Decode(const char* QPS_NULLABLE in, size_t in_len,
                                  Base64Bytes& out);

}  // namespace qps

#endif  // QUICKPS_CANVAS_BASE64_H_
