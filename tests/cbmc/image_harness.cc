#include <stdint.h>
#include <stdlib.h>

#include "libquickps/canvas/image.h"

extern "C" {
int nondet_int(void);
uint8_t nondet_uint8(void);
}

#ifdef __CPROVER__
#define VERIFY_ASSERT(cond, msg) __CPROVER_assert((cond), (msg))
#else
#define VERIFY_ASSERT(cond, msg) ((void)(cond))
#endif

static void verify_assume(bool cond) {
#ifdef __CPROVER__
  __CPROVER_assume(cond);
#else
  (void)cond;
#endif
}

static void verify_create_and_dimensions() {
  int w = nondet_int();
  int h = nondet_int();
  qps::OwnedImage img;
  qps::Status err = qps::ImageCreate(w, h, img);
  if (err != qps::kOk) {
    VERIFY_ASSERT(err == qps::kErrOom && !img.ok(),
                  "ImageCreate OOM leaves OwnedImage empty");
    return;
  }

  VERIFY_ASSERT(img.ok(), "ImageCreate kOk yields valid OwnedImage");
  VERIFY_ASSERT(qps::ImageComplete(*img), "new image starts complete");
  VERIFY_ASSERT(qps::ImageGetSrc(*img) != nullptr, "src never null");
  VERIFY_ASSERT(qps::ImageCrossOrigin(*img) != nullptr,
                "cross_origin never null");

  if (w > 0) {
    VERIFY_ASSERT(qps::ImageWidth(*img) == w, "explicit positive width wins");
  } else {
    VERIFY_ASSERT(qps::ImageWidth(*img) >= 0, "natural width non-negative");
  }
  if (h > 0) {
    VERIFY_ASSERT(qps::ImageHeight(*img) == h, "explicit positive height wins");
  } else {
    VERIFY_ASSERT(qps::ImageHeight(*img) >= 0, "natural height non-negative");
  }

  qps::ImageSetWidth(*img, 42);
  qps::ImageSetHeight(*img, 24);
  VERIFY_ASSERT(qps::ImageWidth(*img) == 42 && qps::ImageHeight(*img) == 24,
                "setters update dimensions");
}

static void verify_load_from_file() {
  qps::OwnedImage img;
  if (qps::ImageCreate(0, 0, img) != qps::kOk) {
    return;
  }

  bool null_ok = qps::ImageLoadFromFile(*img, nullptr);
  VERIFY_ASSERT(!null_ok, "null path fails load");

  bool loaded = qps::ImageLoadFromFile(*img, "a.png");
  VERIFY_ASSERT(loaded == qps::ImageComplete(*img),
                "complete matches load result");
  VERIFY_ASSERT(qps::ImageGetSrc(*img) != nullptr, "src getter safe under OOM");
}

static void verify_set_src_edge_cases() {
  qps::OwnedImage img;
  if (qps::ImageCreate(0, 0, img) != qps::kOk) {
    return;
  }

  int sub = nondet_int();
  if (sub == 0) {
    qps::ImageSetSrc(*img, nullptr);
    VERIFY_ASSERT(!qps::ImageComplete(*img), "null src clears complete");
    VERIFY_ASSERT(qps::ImageGetSrc(*img) != nullptr, "src getter never null");
  } else if (sub == 1) {
    qps::ImageSetSrc(*img, "/a");
    VERIFY_ASSERT(!qps::ImageComplete(*img), "non-data URL disallowed");
  } else if (sub == 2) {
    qps::ImageSetSrc(*img, "data:");
    VERIFY_ASSERT(qps::ImageGetSrc(*img) != nullptr,
                  "data: without comma safe");
  } else {
    qps::ImageSetSrc(*img, "data:,");
    // Self-aliasing must not read freed memory.
    qps::ImageSetSrc(*img, qps::ImageGetSrc(*img));
    VERIFY_ASSERT(qps::ImageGetSrc(*img) != nullptr, "self-alias src safe");
  }
}

static void verify_set_src_data_url() {
  qps::OwnedImage img;
  if (qps::ImageCreate(0, 0, img) != qps::kOk) {
    return;
  }

  char url[9];
  url[0] = 'd';
  url[1] = 'a';
  url[2] = 't';
  url[3] = 'a';
  url[4] = ':';
  url[5] = ',';
  uint8_t c0 = nondet_uint8();
  uint8_t c1 = nondet_uint8();
  verify_assume(c0 != 0u && c1 != 0u);
  url[6] = static_cast<char>(c0);
  url[7] = static_cast<char>(c1);
  url[8] = '\0';

  qps::ImageSetSrc(*img, url);
  VERIFY_ASSERT(qps::ImageGetSrc(*img) != nullptr, "data URL src safe");
}

static void verify_cross_origin() {
  qps::OwnedImage img;
  if (qps::ImageCreate(0, 0, img) != qps::kOk) {
    return;
  }

  if (nondet_int() == 0) {
    qps::ImageSetCrossOrigin(*img, nullptr);
    VERIFY_ASSERT(qps::ImageCrossOrigin(*img) != nullptr,
                  "cross_origin never null");
  } else {
    qps::ImageSetCrossOrigin(*img, "anon");
    // Self-aliasing must not read freed memory.
    qps::ImageSetCrossOrigin(*img, qps::ImageCrossOrigin(*img));
    VERIFY_ASSERT(qps::ImageCrossOrigin(*img) != nullptr,
                  "self-alias cross_origin safe");
  }
}

int main() {
  int mode = nondet_int();
  if (mode == 0) {
    verify_create_and_dimensions();
  } else if (mode == 1) {
    verify_load_from_file();
  } else if (mode == 2) {
    verify_set_src_edge_cases();
  } else if (mode == 3) {
    verify_set_src_data_url();
  } else {
    verify_cross_origin();
  }
  return 0;
}
