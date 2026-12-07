#include "libquickps/canvas/image.h"

#include <stdlib.h>
#include <string.h>

#include "libquickps/canvas/base64.h"
#include "libquickps/canvas/render_backend.h"

namespace qps {

namespace image_detail {

char* dup_str(const char* val) {
  const char* s = val != nullptr ? val : "";
  size_t len = strlen(s);
  char* copy = static_cast<char*>(malloc(len + 1u));
  if (copy == nullptr) {
    return nullptr;
  }
  memcpy(copy, s, len + 1u);
  return copy;
}

char* replace_str(char* old, const char* val) {
  // Allocate before freeing `old` so self-aliasing (e.g., ImageSetSrc(img,
  // ImageGetSrc(img))) cannot read freed memory.
  char* copy = dup_str(val);
  free(old);
  return copy;
}

const char* find_char(const char* s, char ch) {
  for (size_t i = 0; s[i] != '\0'; i++) {
    if (s[i] == ch) {
      return s + i;
    }
  }
  return nullptr;
}

}  // namespace image_detail

Status ImageCreate(int width, int height, OwnedImage& out) {
  out.reset();
  Image* raw = static_cast<Image*>(calloc(1, sizeof(Image)));
  if (raw == nullptr) {
    return kErrOom;
  }
  OwnedImage img(raw);
  raw->surface = RenderBackend::SurfaceCreateHandle();
  raw->src = image_detail::dup_str("");
  raw->cross_origin = image_detail::dup_str("");
  if (raw->surface == nullptr || raw->src == nullptr ||
      raw->cross_origin == nullptr) {
    return kErrOom;
  }
  raw->width = width;
  raw->height = height;
  raw->complete = true;
  out.swap(img);
  return kOk;
}

const BLImageCore* ImageSurfaceConst(const Image& img) {
  return static_cast<const BLImageCore*>(img.surface);
}

void ImageDestroy(Image* img) {
  if (img == nullptr) {
    return;
  }
  RenderBackend::SurfaceDestroyHandle(img->surface);
  free(img->src);
  free(img->cross_origin);
  free(img);
}

bool ImageLoadFromFile(Image& img, const char* path) {
  if (path == nullptr) {
    return false;
  }
  img.src = image_detail::replace_str(img.src, path);
  img.complete = RenderBackend::SurfaceReadFromFile(img.surface, path);
  return img.complete;
}

void ImageSetSrc(Image& img, const char* src) {
  img.src = image_detail::replace_str(img.src, src);
  if (img.src != nullptr && strncmp(img.src, "data:", 5) == 0) {
    const char* comma = image_detail::find_char(img.src, ',');
    if (comma != nullptr) {
      const char* payload = comma + 1;
      qps::Base64Bytes decoded;
      if (qps::Base64Decode(payload, strlen(payload), decoded) == qps::kOk &&
          decoded.size() > 0) {
        (void)RenderBackend::SurfaceReadFromData(img.surface, decoded.data(),
                                                 decoded.size());
      }
    }
    img.complete = true;
  } else {
    // Direct filesystem access via src assignment is disallowed from JS.
    RenderBackend::SurfaceReset(img.surface);
    img.complete = false;
  }
}

const char* ImageGetSrc(const Image& img) {
  return img.src != nullptr ? img.src : "";
}

int ImageNaturalWidth(const Image& img) {
  int w = 0;
  int h = 0;
  if (!RenderBackend::SurfaceGetSize(img.surface, w, h)) {
    return 0;
  }
  return w;
}

int ImageNaturalHeight(const Image& img) {
  int w = 0;
  int h = 0;
  if (!RenderBackend::SurfaceGetSize(img.surface, w, h)) {
    return 0;
  }
  return h;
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
  img.cross_origin = image_detail::replace_str(img.cross_origin, co);
}

}  // namespace qps
