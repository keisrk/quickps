#include <libquickps/canvas/base64.h>
#include <libquickps/canvas/image.h>
#include <stdlib.h>
#include <string.h>

#include <libquickps/owned.hpp>

static char *replace_str(char *old, const char *val) {
  free(old);
  return strdup(val ? val : "");
}

qps_image_t *qps_image_create(int width, int height) {
  qps_image_t *img = (qps_image_t *)calloc(1, sizeof(qps_image_t));
  if (img == NULL) {
    return NULL;
  }
  bl_image_init(&img->surface);
  img->src = strdup("");
  img->cross_origin = strdup("");
  img->width = width;
  img->height = height;
  img->complete = true;
  return img;
}

void qps_image_destroy(qps_image_t *img) {
  if (img == NULL) {
    return;
  }
  bl_image_destroy(&img->surface);
  free(img->src);
  free(img->cross_origin);
  free(img);
}

bool qps_image_load_from_file(qps_image_t *img, const char *path) {
  if (img == NULL || path == NULL) {
    return false;
  }
  img->src = replace_str(img->src, path);
  BLResult res = bl_image_read_from_file(&img->surface, path, NULL);
  img->complete = (res == BL_SUCCESS);
  return img->complete;
}

void qps_image_set_src(qps_image_t *img, const char *src) {
  if (img == NULL) {
    return;
  }
  img->src = replace_str(img->src, src);
  if (strncmp(img->src, "data:", 5) == 0) {
    const char *comma = strchr(img->src, ',');
    if (comma != NULL) {
      const char *payload = comma + 1;
      size_t dec_len = 0;
      qps::OwnedBuf<uint8_t> decoded(
          qps_base64_decode(payload, strlen(payload), &dec_len));
      if (decoded.ok() && dec_len > 0) {
        bl_image_read_from_data(&img->surface, decoded.get(), dec_len, NULL);
      }
    }
    img->complete = true;
  } else {
    /* Direct filesystem access via src assignment is disallowed from JS. */
    bl_image_reset(&img->surface);
    img->complete = false;
  }
}

const char *qps_image_get_src(const qps_image_t *img) {
  return (img && img->src) ? img->src : "";
}

int qps_image_natural_width(const qps_image_t *img) {
  if (img == NULL) {
    return 0;
  }
  BLImageData data;
  if (bl_image_get_data(&img->surface, &data) != BL_SUCCESS) {
    return 0;
  }
  return data.size.w;
}

int qps_image_natural_height(const qps_image_t *img) {
  if (img == NULL) {
    return 0;
  }
  BLImageData data;
  if (bl_image_get_data(&img->surface, &data) != BL_SUCCESS) {
    return 0;
  }
  return data.size.h;
}

int qps_image_width(const qps_image_t *img) {
  if (img == NULL) {
    return 0;
  }
  if (img->width > 0) {
    return img->width;
  }
  return qps_image_natural_width(img);
}

void qps_image_set_width(qps_image_t *img, int w) {
  if (img != NULL) {
    img->width = w;
  }
}

int qps_image_height(const qps_image_t *img) {
  if (img == NULL) {
    return 0;
  }
  if (img->height > 0) {
    return img->height;
  }
  return qps_image_natural_height(img);
}

void qps_image_set_height(qps_image_t *img, int h) {
  if (img != NULL) {
    img->height = h;
  }
}

bool qps_image_complete(const qps_image_t *img) {
  return img ? img->complete : false;
}

const char *qps_image_cross_origin(const qps_image_t *img) {
  return (img && img->cross_origin) ? img->cross_origin : "";
}

void qps_image_set_cross_origin(qps_image_t *img, const char *co) {
  if (img != NULL) {
    img->cross_origin = replace_str(img->cross_origin, co);
  }
}
