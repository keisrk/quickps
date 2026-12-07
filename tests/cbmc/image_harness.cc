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
  qps::Status err = qps::Image::Create(w, h, img);
  if (err != qps::kOk) {
    VERIFY_ASSERT(err == qps::kErrOom && !img.ok(),
                  "Image::Create OOM leaves OwnedImage empty");
    return;
  }

  VERIFY_ASSERT(img.ok(), "Image::Create kOk yields valid OwnedImage");
  qps::Image& ref = img.value();
  VERIFY_ASSERT(ref.complete(), "new image starts complete");
  VERIFY_ASSERT(ref.src() != nullptr, "src never null");
  VERIFY_ASSERT(ref.cross_origin() != nullptr, "cross_origin never null");

  if (w > 0) {
    VERIFY_ASSERT(ref.width() == w, "explicit positive width wins");
  } else {
    VERIFY_ASSERT(ref.width() >= 0, "natural width non-negative");
  }
  if (h > 0) {
    VERIFY_ASSERT(ref.height() == h, "explicit positive height wins");
  } else {
    VERIFY_ASSERT(ref.height() >= 0, "natural height non-negative");
  }

  ref.SetWidth(42);
  ref.SetHeight(24);
  VERIFY_ASSERT(ref.width() == 42 && ref.height() == 24,
                "setters update dimensions");
}

static void verify_load_from_file() {
  qps::OwnedImage img;
  if (qps::Image::Create(0, 0, img) != qps::kOk) {
    return;
  }
  qps::Image& ref = img.value();

  bool null_ok = ref.LoadFromFile(nullptr);
  VERIFY_ASSERT(!null_ok, "null path fails load");

  bool loaded = ref.LoadFromFile("a.png");
  VERIFY_ASSERT(loaded == ref.complete(), "complete matches load result");
  VERIFY_ASSERT(ref.src() != nullptr, "src getter safe under OOM");
}

static void verify_set_src_edge_cases() {
  qps::OwnedImage img;
  if (qps::Image::Create(0, 0, img) != qps::kOk) {
    return;
  }
  qps::Image& ref = img.value();

  int sub = nondet_int();
  if (sub == 0) {
    ref.SetSrc(nullptr);
    VERIFY_ASSERT(!ref.complete(), "null src clears complete");
    VERIFY_ASSERT(ref.src() != nullptr, "src getter never null");
  } else if (sub == 1) {
    ref.SetSrc("/a");
    VERIFY_ASSERT(!ref.complete(), "non-data URL disallowed");
  } else if (sub == 2) {
    ref.SetSrc("data:");
    VERIFY_ASSERT(ref.src() != nullptr, "data: without comma safe");
  } else {
    ref.SetSrc("data:,");
    // Self-aliasing must not read freed memory.
    ref.SetSrc(ref.src());
    VERIFY_ASSERT(ref.src() != nullptr, "self-alias src safe");
  }
}

static void verify_set_src_data_url() {
  qps::OwnedImage img;
  if (qps::Image::Create(0, 0, img) != qps::kOk) {
    return;
  }
  qps::Image& ref = img.value();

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

  ref.SetSrc(url);
  VERIFY_ASSERT(ref.src() != nullptr, "data URL src safe");
}

static void verify_cross_origin() {
  qps::OwnedImage img;
  if (qps::Image::Create(0, 0, img) != qps::kOk) {
    return;
  }
  qps::Image& ref = img.value();

  if (nondet_int() == 0) {
    ref.SetCrossOrigin(nullptr);
    VERIFY_ASSERT(ref.cross_origin() != nullptr, "cross_origin never null");
  } else {
    ref.SetCrossOrigin("anon");
    // Self-aliasing must not read freed memory.
    ref.SetCrossOrigin(ref.cross_origin());
    VERIFY_ASSERT(ref.cross_origin() != nullptr,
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
