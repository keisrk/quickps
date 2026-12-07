#ifndef QUICKPS_OWNED_H_
#define QUICKPS_OWNED_H_

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

namespace qps {

struct FreeDeleter {
  static void Destroy(void* p) { free(p); }
};

struct FileDeleter {
  static void Destroy(FILE* fp) { fclose(fp); }
};

/* Minimal CBMC-safe, Lvalue-only unique ownership pointer (zero-overhead EBO).
 */
template <typename T, typename Deleter = FreeDeleter>
class UniquePtr : private Deleter {
  T* ptr_;

 public:
  UniquePtr() : ptr_(nullptr) {}
  explicit UniquePtr(T* p) : ptr_(p) {}
  ~UniquePtr() {
    if (ptr_ != nullptr) {
      this->Destroy(ptr_);
    }
  }
  UniquePtr(const UniquePtr&) = delete;
  UniquePtr& operator=(const UniquePtr&) = delete;

  T* get() const { return ptr_; }
  bool ok() const { return ptr_ != nullptr; }
  T& operator*() const { return *ptr_; }
  T* operator->() const { return ptr_; }
  T& operator[](size_t i) const { return ptr_[i]; }

  T* release() {
    T* out = ptr_;
    ptr_ = nullptr;
    return out;
  }

  void reset(T* p = nullptr) {
    if (ptr_ != p) {
      if (ptr_ != nullptr) {
        this->Destroy(ptr_);
      }
      ptr_ = p;
    }
  }

  void swap(UniquePtr& other) {
    T* tmp = ptr_;
    ptr_ = other.ptr_;
    other.ptr_ = tmp;
  }
};

typedef UniquePtr<char, FreeDeleter> UniqueCString;
typedef UniquePtr<FILE, FileDeleter> UniqueFile;

template <typename T>
inline bool ReallocateBuf(UniquePtr<T, FreeDeleter>& buf, size_t count) {
  T* prev = buf.release();
  T* next = static_cast<T*>(realloc(prev, count * sizeof(T)));
  if (next == nullptr) {
    buf.reset(prev);
    return false;
  }
  buf.reset(next);
  return true;
}

}  // namespace qps

#endif  // QUICKPS_OWNED_H_
