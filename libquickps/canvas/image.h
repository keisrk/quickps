#ifndef QUICKPS_CANVAS_IMAGE_H_
#define QUICKPS_CANVAS_IMAGE_H_

#include "libquickps/status.h"

struct BLImageCore;

namespace qps {

class OwnedImage;

class Image {
  void* QPS_NULLABLE surface_;
  char* QPS_NULLABLE src_;
  char* QPS_NULLABLE cross_origin_;
  int width_;
  int height_;
  bool complete_;

 public:
  QPS_NODISCARD static Status Create(int width, int height, OwnedImage& out);
  static void Destroy(Image* QPS_NULLABLE img);

  const BLImageCore* QPS_NULLABLE surface_const() const {
    return static_cast<BLImageCore*>(surface_);
  }

  bool LoadFromFile(const char* QPS_NULLABLE path);
  void SetSrc(const char* QPS_NULLABLE src);
  const char* QPS_NONNULL src() const;

  int width() const;
  void SetWidth(int w);
  int height() const;
  void SetHeight(int h);
  int natural_width() const;
  int natural_height() const;
  bool complete() const;
  const char* QPS_NONNULL cross_origin() const;
  void SetCrossOrigin(const char* QPS_NULLABLE co);
};

class OwnedImage {
  Image* QPS_NULLABLE ptr_;

 public:
  OwnedImage() : ptr_(nullptr) {}
  explicit OwnedImage(Image* QPS_NULLABLE p) : ptr_(p) {}
  ~OwnedImage() {
    if (ptr_ != nullptr) {
      Image::Destroy(ptr_);
    }
  }
  OwnedImage(const OwnedImage&) = delete;
  OwnedImage& operator=(const OwnedImage&) = delete;

  bool ok() const { return ptr_ != nullptr; }
  Image& value() { return *ptr_; }
  const Image& value() const { return *ptr_; }

  Image* QPS_NULLABLE release() {
    Image* out = ptr_;
    ptr_ = nullptr;
    return out;
  }

  void reset(Image* QPS_NULLABLE p = nullptr) {
    if (ptr_ != p) {
      if (ptr_ != nullptr) {
        Image::Destroy(ptr_);
      }
      ptr_ = p;
    }
  }

  void swap(OwnedImage& other) {
    Image* tmp = ptr_;
    ptr_ = other.ptr_;
    other.ptr_ = tmp;
  }
};

}  // namespace qps

#endif  // QUICKPS_CANVAS_IMAGE_H_
