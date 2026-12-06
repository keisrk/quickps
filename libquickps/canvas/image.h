#ifndef QUICKPS_CANVAS_IMAGE_H_
#define QUICKPS_CANVAS_IMAGE_H_

#include <blend2d/blend2d.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct qps_image {
  BLImageCore surface;
  char* src;
  char* cross_origin;
  int width;
  int height;
  bool complete;
} qps_image_t;

qps_image_t* qps_image_create(int width, int height);
void qps_image_destroy(qps_image_t* img);

bool qps_image_load_from_file(qps_image_t* img, const char* path);
void qps_image_set_src(qps_image_t* img, const char* src);
const char* qps_image_get_src(const qps_image_t* img);

int qps_image_width(const qps_image_t* img);
void qps_image_set_width(qps_image_t* img, int w);
int qps_image_height(const qps_image_t* img);
void qps_image_set_height(qps_image_t* img, int h);
int qps_image_natural_width(const qps_image_t* img);
int qps_image_natural_height(const qps_image_t* img);
bool qps_image_complete(const qps_image_t* img);
const char* qps_image_cross_origin(const qps_image_t* img);
void qps_image_set_cross_origin(qps_image_t* img, const char* co);

#ifdef __cplusplus
}
#endif

#endif /* QUICKPS_CANVAS_IMAGE_H_ */
