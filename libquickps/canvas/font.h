#ifndef QUICKPS_CANVAS_FONT_H_
#define QUICKPS_CANVAS_FONT_H_

#include <blend2d/blend2d.h>
#include <libquickps/canvas/font_parse.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct qps_font_registry qps_font_registry_t;

qps_font_registry_t *qps_font_registry_get(void);

bool qps_font_registry_register_file(qps_font_registry_t *reg,
                                     const char *path);
bool qps_font_registry_register_memory(qps_font_registry_t *reg,
                                       const void *data, size_t size);

/* Resolves `spec` into `out_font` (must already be initialized via
 * bl_font_init). */
void qps_font_registry_resolve(qps_font_registry_t *reg,
                               const qps_parsed_font_spec_t *spec,
                               BLFontCore *out_font);

size_t qps_font_registry_face_count(const qps_font_registry_t *reg);
size_t qps_font_registry_family_count(const qps_font_registry_t *reg);

#ifdef __cplusplus
}
#endif

#endif /* QUICKPS_CANVAS_FONT_H_ */
