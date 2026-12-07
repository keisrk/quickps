#include "libquickps/canvas/image.h"

#include <stdlib.h>
#include <string.h>

#include "libquickps/canvas/base64.h"
#include "libquickps/owned.h"

namespace qps {

namespace {

char* replace_str(char* old, const char* val) {
  free(old);
  return strdup(val ? val : "");
}

}  // namespace

Status ImageCreate(int width, int height, UniqueImage& out) {
  out.reset();
  UniqueImage img(static_cast<Image*>(calloc(1, sizeof(Image))));
  if (!img.ok()) {
    return kErrOom;
  }
  bl_image_init(&img->surface);
  img->src = strdup("");
  img->cross_origin = strdup("");
  img->width = width;
  img->height = height;
  img->complete = true;
  out.swap(img);
  return kOk;
}

void ImageDestroy(Image* img) {
  if (img == nullptr) {
    return;
  }
  bl_image_destroy(&img->surface);
  free(img->src);
  free(img->cross_origin);
  free(img);
}

bool ImageLoadFromFile(Image& img, const char* path) {
  if (path == nullptr) {
    return false;
  }
  img.src = replace_str(img.src, path);
  BLResult res = bl_image_read_from_file(&img.surface, path, nullptr);
  img.complete = (res == BL_SUCCESS);
  return img.complete;
}

void ImageSetSrc(Image& img, const char* src) {
  img.src = replace_str(img.src, src);
  if (img.src != nullptr && strncmp(img.src, "data:", 5) == 0) {
    const char* comma = strchr(img.src, ',');
    if (comma != nullptr) {
      const char* payload = comma + 1;
      size_t dec_len = 0;
      qps::UniquePtr<uint8_t> decoded;
      if (qps::Base64Decode(payload, strlen(payload), decoded, dec_len) ==
              qps::kOk &&
          dec_len > 0) {
        bl_image_read_from_data(&img.surface, decoded.get(), dec_len, nullptr);
      }
    }
    img.complete = true;
  } else {
    // Direct filesystem access via src assignment is disallowed from JS.
    bl_image_reset(&img.surface);
    img.complete = false;
  }
}

const char* ImageGetSrc(const Image& img) {
  return img.src != nullptr ? img.src : "";
}

int ImageNaturalWidth(const Image& img) {
  BLImageData data;
  if (bl_image_get_data(&img.surface, &data) != BL_SUCCESS) {
    return 0;
  }
  return data.size.w;
}

int ImageNaturalHeight(const Image& img) {
  BLImageData data;
  if (bl_image_get_data(&img.surface, &data) != BL_SUCCESS) {
    return 0;
  }
  return data.size.h;
}

int ImageWidth(const Image& img) {
  if (img.width > 0) {
    return img.width;
  }
  return ImageNaturalWidth(img);
}

void ImageSetWidth(Image& img, int w) { img.width = w; }

int ImageHeight(const Image& img) {
  if (img.height > 0) {
    return img.height;
  }
  return ImageNaturalHeight(img);
}

void ImageSetHeight(Image& img, int h) { img.height = h; }

bool ImageComplete(const Image& img) { return img.complete; }

const char* ImageCrossOrigin(const Image& img) {
  return img.cross_origin != nullptr ? img.cross_origin : "";
}

void ImageSetCrossOrigin(Image& img, const char* co) {
  img.cross_origin = replace_str(img.cross_origin, co);
}

}  // namespace qps
