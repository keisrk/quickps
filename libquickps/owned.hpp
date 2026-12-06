#ifndef QUICKPS_OWNED_HPP_
#define QUICKPS_OWNED_HPP_

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

namespace qps {

/* Minimal CBMC-safe RAII wrapper for malloc/calloc/realloc-owned buffers. */
template <typename T>
class OwnedBuf {
  T* ptr_;

 public:
  OwnedBuf() : ptr_(nullptr) {}
  explicit OwnedBuf(T* p) : ptr_(p) {}
  ~OwnedBuf() { free(ptr_); }
  OwnedBuf(const OwnedBuf&) = delete;
  OwnedBuf& operator=(const OwnedBuf&) = delete;

  T* get() const { return ptr_; }
  bool ok() const { return ptr_ != nullptr; }
  T& operator[](size_t i) const { return ptr_[i]; }

  T* release() {
    T* out = ptr_;
    ptr_ = nullptr;
    return out;
  }

  void reset(T* p = nullptr) {
    if (ptr_ != p) {
      free(ptr_);
      ptr_ = p;
    }
  }

  bool reallocate(size_t count) {
    T* next = static_cast<T*>(realloc(ptr_, count * sizeof(T)));
    if (next == nullptr) {
      return false;
    }
    ptr_ = next;
    return true;
  }

  void swap(OwnedBuf& other) {
    T* tmp = ptr_;
    ptr_ = other.ptr_;
    other.ptr_ = tmp;
  }
};

/* Minimal CBMC-safe RAII wrapper for stdio FILE* handles. */
class OwnedFile {
  FILE* fp_;

 public:
  OwnedFile() : fp_(nullptr) {}
  explicit OwnedFile(FILE* fp) : fp_(fp) {}
  ~OwnedFile() {
    if (fp_ != nullptr) {
      fclose(fp_);
    }
  }
  OwnedFile(const OwnedFile&) = delete;
  OwnedFile& operator=(const OwnedFile&) = delete;

  FILE* get() const { return fp_; }
  bool ok() const { return fp_ != nullptr; }

  void reset(FILE* fp = nullptr) {
    if (fp_ != fp) {
      if (fp_ != nullptr) {
        fclose(fp_);
      }
      fp_ = fp;
    }
  }
};

}  // namespace qps

#endif  // QUICKPS_OWNED_HPP_
