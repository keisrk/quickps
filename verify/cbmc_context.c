#include <assert.h>
#include <libquickps/canvas/context.c>
#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>

#ifdef __CPROVER__
extern int nondet_int(void);
extern uint32_t nondet_uint32(void);
extern bool nondet_bool(void);
#else
static int nondet_int(void) { return 1; }
static uint32_t nondet_uint32(void) { return 1; }
static bool nondet_bool(void) { return false; }
#endif

/* --- Blend2D black-box stubs with 1-byte sentinel leak tracking --- */

static void sentinel_init(void *obj) {
  void **slot = (void **)obj;
  *slot = malloc(1u);
#ifdef __CPROVER__
  __CPROVER_assume(*slot != NULL);
#endif
}

static void sentinel_destroy(void *obj) {
  void **slot = (void **)obj;
  free(*slot);
  *slot = NULL;
}

BLResult bl_image_init(BLImageCore *self) {
  sentinel_init(self);
  return BL_SUCCESS;
}

BLResult bl_image_init_weak(BLImageCore *self, const BLImageCore *other) {
  (void)other;
  sentinel_init(self);
  return BL_SUCCESS;
}

BLResult bl_image_init_move(BLImageCore *self, BLImageCore *other) {
  void **dst = (void **)self;
  void **src = (void **)other;
  *dst = *src;
  *src = NULL;
  return BL_SUCCESS;
}

BLResult bl_image_destroy(BLImageCore *self) {
  sentinel_destroy(self);
  return BL_SUCCESS;
}

BLResult bl_image_reset(BLImageCore *self) {
  sentinel_destroy(self);
  return BL_SUCCESS;
}

BLResult bl_image_create(BLImageCore *self, int w, int h, BLFormat format) {
  (void)self;
  (void)w;
  (void)h;
  (void)format;
  return nondet_bool() ? BL_ERROR_OUT_OF_MEMORY : BL_SUCCESS;
}

static uint8_t g_fake_surface[2 * 2 * 4];

BLResult bl_image_get_data(const BLImageCore *self, BLImageData *data_out) {
  (void)self;
  data_out->pixel_data = g_fake_surface;
  data_out->stride = 2 * 4;
  data_out->size.w = 2;
  data_out->size.h = 2;
  data_out->format = BL_FORMAT_PRGB32;
  data_out->flags = 0;
  return BL_SUCCESS;
}

BLResult bl_image_make_mutable(BLImageCore *self, BLImageData *data_out) {
  return bl_image_get_data(self, data_out);
}

BLResult bl_context_init(BLContextCore *self) {
  sentinel_init(self);
  return BL_SUCCESS;
}

BLResult bl_context_init_as(BLContextCore *self, BLImageCore *image,
                            const BLContextCreateInfo *cci) {
  (void)image;
  (void)cci;
  sentinel_init(self);
  return BL_SUCCESS;
}

BLResult bl_context_destroy(BLContextCore *self) {
  sentinel_destroy(self);
  return BL_SUCCESS;
}

BLResult bl_context_begin(BLContextCore *self, BLImageCore *image,
                          const BLContextCreateInfo *cci) {
  (void)self;
  (void)image;
  (void)cci;
  return BL_SUCCESS;
}

BLResult bl_context_end(BLContextCore *self) {
  (void)self;
  return BL_SUCCESS;
}

BLResult bl_context_flush(BLContextCore *self, BLContextFlushFlags flags) {
  (void)self;
  (void)flags;
  return BL_SUCCESS;
}

BLResult bl_context_clear_all(BLContextCore *self) {
  (void)self;
  return BL_SUCCESS;
}

BLResult bl_context_save(BLContextCore *self, BLContextCookie *cookie) {
  (void)self;
  (void)cookie;
  return BL_SUCCESS;
}

BLResult bl_context_restore(BLContextCore *self,
                            const BLContextCookie *cookie) {
  (void)self;
  (void)cookie;
  return BL_SUCCESS;
}

BLResult bl_context_set_stroke_dash_array(BLContextCore *self,
                                          const BLArrayCore *dash_array) {
  (void)self;
  (void)dash_array;
  return BL_SUCCESS;
}

BLResult bl_context_get_stroke_dash_array(const BLContextCore *self,
                                          BLArrayCore *dash_array_out) {
  (void)self;
  (void)dash_array_out;
  return BL_SUCCESS;
}

BLResult bl_context_set_fill_style_rgba(BLContextCore *self,
                                        const BLRgba *rgba) {
  (void)self;
  (void)rgba;
  return BL_SUCCESS;
}

BLResult bl_context_set_stroke_style_rgba(BLContextCore *self,
                                          const BLRgba *rgba) {
  (void)self;
  (void)rgba;
  return BL_SUCCESS;
}

BLResult bl_path_init(BLPathCore *self) {
  sentinel_init(self);
  return BL_SUCCESS;
}

BLResult bl_path_clear(BLPathCore *self) {
  (void)self;
  return BL_SUCCESS;
}

BLResult bl_path_destroy(BLPathCore *self) {
  sentinel_destroy(self);
  return BL_SUCCESS;
}

void qps_parsed_font_spec_init_default(qps_parsed_font_spec_t *spec) {
  memset(spec, 0, sizeof(*spec));
  spec->size_px = 10.0f;
  spec->weight = 400u;
}

BLResult bl_font_init(BLFontCore *self) {
  sentinel_init(self);
  return BL_SUCCESS;
}

BLResult bl_font_destroy(BLFontCore *self) {
  sentinel_destroy(self);
  return BL_SUCCESS;
}

BLResult bl_font_assign_weak(BLFontCore *self, const BLFontCore *other) {
  (void)self;
  (void)other;
  return BL_SUCCESS;
}

BLResult bl_array_init(BLArrayCore *self, BLObjectType array_type) {
  (void)array_type;
  sentinel_init(self);
  return BL_SUCCESS;
}

BLResult bl_array_destroy(BLArrayCore *self) {
  sentinel_destroy(self);
  return BL_SUCCESS;
}

BLResult bl_array_reserve(BLArrayCore *self, size_t n) {
  (void)self;
  (void)n;
  return BL_SUCCESS;
}

BLResult bl_array_append_data(BLArrayCore *self, const void *items, size_t n) {
  (void)self;
  (void)items;
  (void)n;
  return BL_SUCCESS;
}

BLResult bl_array_assign_data(BLArrayCore *self, const void *items, size_t n) {
  (void)self;
  (void)items;
  (void)n;
  return BL_SUCCESS;
}

static double g_fake_dash[2] = {3.0, 5.0};

size_t bl_array_get_size(const BLArrayCore *self) {
  (void)self;
  uint32_t n = nondet_uint32();
#ifdef __CPROVER__
  __CPROVER_assume(n <= 2u);
#else
  if (n > 2u) n = 2u;
#endif
  return n;
}

const void *bl_array_get_data(const BLArrayCore *self) {
  (void)self;
  return g_fake_dash;
}

/* --- Focused verification scenarios --- */

static void verify_canvas_lifecycle(void) {
  int w = nondet_int();
  int h = nondet_int();
#ifdef __CPROVER__
  __CPROVER_assume(w >= -1 && w <= 4);
  __CPROVER_assume(h >= -1 && h <= 4);
#else
  w = 2;
  h = 2;
#endif
  qps_canvas_t *cvs = qps_canvas_create(w, h);
  if (cvs == NULL) return;

  qps_context_t *ctx = qps_context_create(cvs);
  if (ctx != NULL) {
    qps_canvas_set_width(cvs, 2);
    qps_canvas_set_height(cvs, 0);
    qps_context_destroy(ctx);
  }
  qps_canvas_destroy(cvs);
}

static void verify_get_image_data(void) {
  qps_canvas_t cvs = {0};
  cvs.width = 2;
  cvs.height = 2;
  qps_context_t ctx = {0};
  ctx.canvas = &cvs;

  int sx = nondet_int();
  int sy = nondet_int();
  qps_image_data_t img = qps_context_get_image_data(&ctx, sx, sy, 1, 1);
  free(img.data);
}

static void verify_put_image_data(void) {
  qps_canvas_t cvs = {0};
  cvs.width = 2;
  cvs.height = 2;
  qps_context_t ctx = {0};
  ctx.canvas = &cvs;

  uint8_t pixels[4] = {10, 20, 30, 128};
  qps_image_data_t img = {1, 1, pixels, sizeof(pixels)};
  int dx = nondet_int();
  int dy = nondet_int();
  BLRectI dirty = {nondet_int(), nondet_int(), nondet_int(), nondet_int()};
  qps_context_put_image_data(&ctx, &img, dx, dy, &dirty);
}

static void verify_line_dash(void) {
  qps_context_t ctx = {0};
  size_t dash_cnt = 0;
  double *dash_out = qps_context_get_line_dash(&ctx, &dash_cnt);
  free(dash_out);
}

int main(void) {
  int mode = nondet_int();
  if (mode == 0) {
    verify_canvas_lifecycle();
  } else if (mode == 1) {
    verify_get_image_data();
  } else if (mode == 2) {
    verify_put_image_data();
  } else {
    verify_line_dash();
  }
  return 0;
}
