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
  // Allocate before freeing `old` so self-aliasing (e.g., img.SetSrc(
  // img.src())) cannot read freed memory.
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

Status Image::Create(int width, int height, OwnedImage& out) {
  out.reset();
  qps::Image* raw = static_cast<qps::Image*>(calloc(1, sizeof(*raw)));
  if (raw == nullptr) {
    return kErrOom;
  }
  OwnedImage img(raw);
  raw->surface_ = RenderBackend::SurfaceCreateHandle();
  raw->src_ = image_detail::dup_str("");
  raw->cross_origin_ = image_detail::dup_str("");
  if (raw->surface_ == nullptr || raw->src_ == nullptr ||
      raw->cross_origin_ == nullptr) {
    return kErrOom;
  }
  raw->width_ = width;
  raw->height_ = height;
  raw->complete_ = true;
  out.swap(img);
  return kOk;
}

void Image::Destroy(Image* img) {
  if (img == nullptr) {
    return;
  }
  RenderBackend::SurfaceDestroyHandle(img->surface_);
  free(img->src_);
  free(img->cross_origin_);
  free(img);
}

bool Image::LoadFromFile(const char* path) {
  if (path == nullptr) {
    return false;
  }
  src_ = image_detail::replace_str(src_, path);
  complete_ = RenderBackend::SurfaceReadFromFile(surface_, path);
  return complete_;
}

void Image::SetSrc(const char* src) {
  src_ = image_detail::replace_str(src_, src);
  if (src_ != nullptr && strncmp(src_, "data:", 5) == 0) {
    const char* comma = image_detail::find_char(src_, ',');
    if (comma != nullptr) {
      const char* payload = comma + 1;
      qps::Base64Bytes decoded;
      if (qps::Base64Decode(payload, strlen(payload), decoded) == qps::kOk &&
          decoded.size() > 0) {
        (void)RenderBackend::SurfaceReadFromData(surface_, decoded.data(),
                                                 decoded.size());
      }
    }
    complete_ = true;
  } else {
    // Direct filesystem access via src assignment is disallowed from JS.
    RenderBackend::SurfaceReset(surface_);
    complete_ = false;
  }
}

const char* Image::src() const { return src_ != nullptr ? src_ : ""; }

int Image::natural_width() const {
  int w = 0;
  int h = 0;
  if (!RenderBackend::SurfaceGetSize(surface_, w, h)) {
    return 0;
  }
  return w;
}

int Image::natural_height() const {
  int w = 0;
  int h = 0;
  if (!RenderBackend::SurfaceGetSize(surface_, w, h)) {
    return 0;
  }
  return h;
}

int Image::width() const {
  if (width_ > 0) {
    return width_;
  }
  return natural_width();
}

void Image::SetWidth(int w) { width_ = w; }

int Image::height() const {
  if (height_ > 0) {
    return height_;
  }
  return natural_height();
}

void Image::SetHeight(int h) { height_ = h; }

bool Image::complete() const { return complete_; }

const char* Image::cross_origin() const {
  return cross_origin_ != nullptr ? cross_origin_ : "";
}

void Image::SetCrossOrigin(const char* co) {
  cross_origin_ = image_detail::replace_str(cross_origin_, co);
}

}  // namespace qps
