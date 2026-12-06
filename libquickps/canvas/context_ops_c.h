#ifndef QUICKPS_CANVAS_CONTEXT_OPS_C_H_
#define QUICKPS_CANVAS_CONTEXT_OPS_C_H_

#include <libquickps/canvas/context.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct qps_bl_ctx_ref {
  BLContextCore *bl_ctx;
  BLImageCore *bl_surface;
} qps_bl_ctx_ref_t;

qps_image_data_t qps_context_op_get_image_data(qps_bl_ctx_ref_t *ref, int sx,
                                               int sy, int sw, int sh);
void qps_context_op_put_image_data(qps_bl_ctx_ref_t *ref,
                                   const qps_image_data_t *data, int dx, int dy,
                                   const BLRectI *dirty_rect);
void qps_context_op_set_line_dash(qps_bl_ctx_ref_t *ref, const double *segments,
                                  size_t count);
double *qps_context_op_get_line_dash(const qps_bl_ctx_ref_t *ref,
                                     size_t *out_count);

#ifdef __cplusplus
}
#endif

#endif /* QUICKPS_CANVAS_CONTEXT_OPS_C_H_ */
