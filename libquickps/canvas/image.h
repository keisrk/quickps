#ifndef QUICKPS_CANVAS_IMAGE_H_
#define QUICKPS_CANVAS_IMAGE_H_

#include <blend2d/blend2d.h>

namespace qps {

struct Image {
  BLImageCore surface;
  char* src;
  char* cross_origin;
  int width;
  int height;
  bool complete;
};

Image* ImageCreate(int width, int height);
void ImageDestroy(Image* img);

bool ImageLoadFromFile(Image* img, const char* path);
void ImageSetSrc(Image* img, const char* src);
const char* ImageGetSrc(const Image* img);

int ImageWidth(const Image* img);
void ImageSetWidth(Image* img, int w);
int ImageHeight(const Image* img);
void ImageSetHeight(Image* img, int h);
int ImageNaturalWidth(const Image* img);
int ImageNaturalHeight(const Image* img);
bool ImageComplete(const Image* img);
const char* ImageCrossOrigin(const Image* img);
void ImageSetCrossOrigin(Image* img, const char* co);

}  // namespace qps

#endif  // QUICKPS_CANVAS_IMAGE_H_
