#ifndef QUICKPS_QUICKPS_H_
#define QUICKPS_QUICKPS_H_

#include <libquickps/canvas/context.h>
#include <libquickps/canvas/facade.h>
#include <libquickps/status.h>
#include <quickjs.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdio.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
  const char *id;
  const char *path;
} qps_image_spec_t;

typedef struct {
  int width;
  int height;
  const qps_image_spec_t *images;
  size_t image_count;
  qps_on_draw_fn on_draw;
  void *on_draw_user_data;
} qps_scope_config_t;

typedef struct {
  JSRuntime *rt;
  JSContext *ctx;
  JSValue paper;
  JSValue canvas_ctor;
  JSValue c2d_ctor;
  JSValue create_canvas_fn;
} qps_t;

QPS_NODISCARD qps_status_t qps_init(qps_t *qps);
void qps_terminate(qps_t *qps);

/* Dump pending JS exception and stack trace to `out`. */
void qps_dump_error(JSContext *ctx, FILE *out);

QPS_NODISCARD qps_status_t qps_register_image(qps_t *qps, const char *id,
                                              const char *path);

/* Injects PaperScope and returns a new JSValue for HTMLCanvasElement
 * (caller must pass to qps_setup or JS_FreeValue). */
QPS_NODISCARD qps_status_t qps_create_canvas(qps_t *qps, int width, int height,
                                             JSValue *out_canvas);

/* Pre-registers images, creates canvas, attaches optional on_draw callback. */
QPS_NODISCARD qps_status_t qps_define_scope(qps_t *qps,
                                            const qps_scope_config_t *config,
                                            JSValue *out_canvas);

/* Consumes `canvas` (frees it), creates and sets up PaperScope in `out_scope`
 * (caller frees `out_scope` with JS_FreeValue). */
QPS_NODISCARD qps_status_t qps_setup(qps_t *qps, JSValue canvas,
                                     JSValue *out_scope);

/* Compiles PaperScript source into `out_code` (caller frees with JS_FreeValue).
 */
QPS_NODISCARD qps_status_t qps_compile(qps_t *qps, const char *source,
                                       JSValue *out_code);

/* Executes compiled PaperScript `code` in `scope` and calls `view.draw()`. */
QPS_NODISCARD qps_status_t qps_execute(qps_t *qps, JSValueConst scope,
                                       JSValueConst code);

/* Exports SVG string (caller frees `*out_svg` with free()). */
QPS_NODISCARD qps_status_t qps_export_svg(qps_t *qps, JSValueConst scope,
                                          char **out_svg);

#ifdef __cplusplus
}
#endif

#endif /* QUICKPS_QUICKPS_H_ */
