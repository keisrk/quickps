#ifndef QUICKPS_CANVAS_CONTEXT_H_
#define QUICKPS_CANVAS_CONTEXT_H_

#include <blend2d/blend2d.h>
#include <libquickps/canvas/font.h>
#include <libquickps/canvas/style.h>

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define QPS_MAX_CANVAS_DIM 16384
#define QPS_MAX_SAVE_DEPTH 1024

typedef struct qps_canvas qps_canvas_t;
typedef struct qps_context qps_context_t;

typedef void (*qps_on_draw_fn)(qps_canvas_t *canvas, void *user_data);

typedef struct {
  int width;
  int height;
  uint8_t *data; /* RGBA, size = width * height * 4; caller frees with free() */
  size_t data_len;
} qps_image_data_t;

typedef struct {
  double width;
  double actual_bounding_box_left;
  double actual_bounding_box_right;
  double actual_bounding_box_ascent;
  double actual_bounding_box_descent;
  double font_bounding_box_ascent;
  double font_bounding_box_descent;
  double em_height_ascent;
  double em_height_descent;
} qps_text_metrics_t;

/* --- Canvas --- */
qps_canvas_t *qps_canvas_create(int width, int height);
void qps_canvas_destroy(qps_canvas_t *canvas);

BLImageCore *qps_canvas_surface(qps_canvas_t *canvas);
const BLImageCore *qps_canvas_surface_const(const qps_canvas_t *canvas);
int qps_canvas_width(const qps_canvas_t *canvas);
int qps_canvas_height(const qps_canvas_t *canvas);
void qps_canvas_set_width(qps_canvas_t *canvas, int width);
void qps_canvas_set_height(qps_canvas_t *canvas, int height);
const char *qps_canvas_get_attribute(const qps_canvas_t *canvas,
                                     const char *attr);
bool qps_canvas_has_attribute(const qps_canvas_t *canvas, const char *attr);
bool qps_canvas_write(const qps_canvas_t *canvas, const char *path);
/* Returns newly allocated NUL-terminated data URL (caller frees). */
char *qps_canvas_to_data_url(const qps_canvas_t *canvas, const char *type);
void qps_canvas_set_on_draw(qps_canvas_t *canvas, qps_on_draw_fn fn,
                            void *user_data);
void qps_canvas_invoke_on_draw(qps_canvas_t *canvas);

/* --- Context2D --- */
qps_context_t *qps_context_create(qps_canvas_t *canvas);
void qps_context_destroy(qps_context_t *ctx);

qps_canvas_t *qps_context_canvas(const qps_context_t *ctx);
void qps_context_detach_canvas(qps_context_t *ctx);
void qps_context_rebind(qps_context_t *ctx);
BLContextCore *qps_context_bl(qps_context_t *ctx);

bool qps_context_save(qps_context_t *ctx);
void qps_context_restore(qps_context_t *ctx);
void qps_context_scale(qps_context_t *ctx, double x, double y);
void qps_context_rotate(qps_context_t *ctx, double angle);
void qps_context_translate(qps_context_t *ctx, double x, double y);
void qps_context_transform(qps_context_t *ctx, double a, double b, double c,
                           double d, double e, double f);
void qps_context_set_transform(qps_context_t *ctx, double a, double b, double c,
                               double d, double e, double f);

void qps_context_create_linear_gradient(qps_context_t *ctx, double x0,
                                        double y0, double x1, double y1,
                                        qps_style_t *out_style);
void qps_context_create_radial_gradient(qps_context_t *ctx, double x0,
                                        double y0, double r0, double x1,
                                        double y1, double r1,
                                        qps_style_t *out_style);
void qps_context_create_pattern(qps_context_t *ctx, const qps_canvas_t *image,
                                const char *repetition, qps_style_t *out_style);

void qps_context_clear_rect(qps_context_t *ctx, double x, double y, double w,
                            double h);
void qps_context_fill_rect(qps_context_t *ctx, double x, double y, double w,
                           double h);
void qps_context_stroke_rect(qps_context_t *ctx, double x, double y, double w,
                             double h);

void qps_context_begin_path(qps_context_t *ctx);
void qps_context_close_path(qps_context_t *ctx);
void qps_context_move_to(qps_context_t *ctx, double x, double y);
void qps_context_line_to(qps_context_t *ctx, double x, double y);
void qps_context_quadratic_curve_to(qps_context_t *ctx, double cpx, double cpy,
                                    double x, double y);
void qps_context_bezier_curve_to(qps_context_t *ctx, double cp1x, double cp1y,
                                 double cp2x, double cp2y, double x, double y);
/* Returns false if radius < 0 (caller should throw). */
bool qps_context_arc_to(qps_context_t *ctx, double x1, double y1, double x2,
                        double y2, double radius);
void qps_context_rect(qps_context_t *ctx, double x, double y, double w,
                      double h);
/* Returns false if radius < 0 (caller should throw). */
bool qps_context_arc(qps_context_t *ctx, double x, double y, double radius,
                     double start_angle, double end_angle, bool anticlockwise);

void qps_context_fill(qps_context_t *ctx, const char *fill_rule);
void qps_context_stroke(qps_context_t *ctx);
void qps_context_clip(qps_context_t *ctx, const char *fill_rule);
bool qps_context_is_point_in_path(qps_context_t *ctx, double x, double y,
                                  const char *fill_rule);

void qps_context_fill_text(qps_context_t *ctx, const char *text, double x,
                           double y, bool has_max_width, double max_width);
void qps_context_stroke_text(qps_context_t *ctx, const char *text, double x,
                             double y, bool has_max_width, double max_width);
qps_text_metrics_t qps_context_measure_text(qps_context_t *ctx,
                                            const char *text);

void qps_context_draw_image_xy(qps_context_t *ctx, const BLImageCore *image,
                               double dx, double dy);
void qps_context_draw_image_rect(qps_context_t *ctx, const BLImageCore *image,
                                 const BLRect *dst);
void qps_context_draw_image_sub(qps_context_t *ctx, const BLImageCore *image,
                                const BLRect *dst, const BLRectI *src);

qps_image_data_t qps_context_get_image_data(qps_context_t *ctx, int sx, int sy,
                                            int sw, int sh);
void qps_context_put_image_data(qps_context_t *ctx,
                                const qps_image_data_t *data, int dx, int dy,
                                const BLRectI *dirty_rect);

bool qps_context_get_image_smoothing_enabled(const qps_context_t *ctx);
void qps_context_set_image_smoothing_enabled(qps_context_t *ctx, bool enabled);

void qps_context_set_line_dash(qps_context_t *ctx, const double *segments,
                               size_t count);
/* Allocates and returns array of doubles (caller frees). Sets *out_count. */
double *qps_context_get_line_dash(const qps_context_t *ctx, size_t *out_count);
double qps_context_get_line_dash_offset(const qps_context_t *ctx);
void qps_context_set_line_dash_offset(qps_context_t *ctx, double offset);

double qps_context_get_line_width(const qps_context_t *ctx);
void qps_context_set_line_width(qps_context_t *ctx, double width);
const char *qps_context_get_line_cap(const qps_context_t *ctx);
void qps_context_set_line_cap(qps_context_t *ctx, const char *cap);
const char *qps_context_get_line_join(const qps_context_t *ctx);
void qps_context_set_line_join(qps_context_t *ctx, const char *join);
double qps_context_get_miter_limit(const qps_context_t *ctx);
void qps_context_set_miter_limit(qps_context_t *ctx, double limit);
double qps_context_get_global_alpha(const qps_context_t *ctx);
void qps_context_set_global_alpha(qps_context_t *ctx, double alpha);
const char *qps_context_get_global_composite_operation(
    const qps_context_t *ctx);
void qps_context_set_global_composite_operation(qps_context_t *ctx,
                                                const char *op);

const char *qps_context_get_font(const qps_context_t *ctx);
void qps_context_set_font(qps_context_t *ctx, const char *font);
const char *qps_context_get_text_align(const qps_context_t *ctx);
void qps_context_set_text_align(qps_context_t *ctx, const char *align);
const char *qps_context_get_text_baseline(const qps_context_t *ctx);
void qps_context_set_text_baseline(qps_context_t *ctx, const char *baseline);
const char *qps_context_get_direction(const qps_context_t *ctx);
void qps_context_set_direction(qps_context_t *ctx, const char *dir);
const char *qps_context_get_letter_spacing(const qps_context_t *ctx);
void qps_context_set_letter_spacing(qps_context_t *ctx, const char *spacing);

void qps_context_get_fill_style(const qps_context_t *ctx,
                                qps_style_t *out_style);
void qps_context_set_fill_style(qps_context_t *ctx, const qps_style_t *style);
void qps_context_set_fill_color(qps_context_t *ctx, qps_color_t color);
void qps_context_get_stroke_style(const qps_context_t *ctx,
                                  qps_style_t *out_style);
void qps_context_set_stroke_style(qps_context_t *ctx, const qps_style_t *style);
void qps_context_set_stroke_color(qps_context_t *ctx, qps_color_t color);

#ifdef __cplusplus
}
#endif

#endif /* QUICKPS_CANVAS_CONTEXT_H_ */
