#ifndef QUICKPS_CANVAS_IMAGE_H_
#define QUICKPS_CANVAS_IMAGE_H_

#include "libquickps/status.h"

struct BLImageCore;

namespace qps {

struct Image {
  void* QPS_NULLABLE surface;
  char* QPS_NULLABLE src;
  char* QPS_NULLABLE cross_origin;
  int width;
  int height;
  bool complete;
};

void ImageDestroy(Image* QPS_NULLABLE img);

class OwnedImage {
  Image* QPS_NULLABLE ptr_;

 public:
  OwnedImage() : ptr_(nullptr) {}
  explicit OwnedImage(Image* QPS_NULLABLE p) : ptr_(p) {}
  ~OwnedImage() {
    if (ptr_ != nullptr) {
      ImageDestroy(ptr_);
    }
  }
  OwnedImage(const OwnedImage&) = delete;
  OwnedImage& operator=(const OwnedImage&) = delete;

  Image* QPS_NULLABLE get() const { return ptr_; }
  bool ok() const { return ptr_ != nullptr; }
  Image& operator*() const { return *ptr_; }
  Image* QPS_NULLABLE operator->() const { return ptr_; }

  Image* QPS_NULLABLE release() {
    Image* out = ptr_;
    ptr_ = nullptr;
    return out;
  }

  void reset(Image* QPS_NULLABLE p = nullptr) {
    if (ptr_ != p) {
      if (ptr_ != nullptr) {
        ImageDestroy(ptr_);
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

QPS_NODISCARD Status ImageCreate(int width, int height, OwnedImage& out);

const BLImageCore* QPS_NULLABLE ImageSurfaceConst(const Image& img);

bool ImageLoadFromFile(Image& img, const char* QPS_NULLABLE path);
void ImageSetSrc(Image& img, const char* QPS_NULLABLE src);
const char* QPS_NONNULL ImageGetSrc(const Image& img);

int ImageWidth(const Image& img);
void ImageSetWidth(Image& img, int w);
int ImageHeight(const Image& img);
void ImageSetHeight(Image& img, int h);
int ImageNaturalWidth(const Image& img);
int ImageNaturalHeight(const Image& img);
bool ImageComplete(const Image& img);
const char* QPS_NONNULL ImageCrossOrigin(const Image& img);
void ImageSetCrossOrigin(Image& img, const char* QPS_NULLABLE co);

}  // namespace qps

#endif  // QUICKPS_CANVAS_IMAGE_H_
