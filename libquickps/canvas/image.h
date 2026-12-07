#ifndef QUICKPS_CANVAS_IMAGE_H_
#define QUICKPS_CANVAS_IMAGE_H_

#include <blend2d/blend2d.h>

#include "libquickps/owned.h"
#include "libquickps/status.h"

namespace qps {

struct Image {
  BLImageCore surface;
  char* QPS_NULLABLE src;
  char* QPS_NULLABLE cross_origin;
  int width;
  int height;
  bool complete;
};

void ImageDestroy(Image* QPS_NULLABLE img);

struct ImageDeleter {
  static void Destroy(Image* QPS_NONNULL img) { ImageDestroy(img); }
};

typedef UniquePtr<Image, ImageDeleter> UniqueImage;

QPS_NODISCARD Status ImageCreate(int width, int height, UniqueImage& out);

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
