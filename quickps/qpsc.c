#include <libquickps/logger.h>
#include <libquickps/quickps.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static const char *kUsage =
    "qpsc PaperScript compiler\n"
    "\n"
    "-h,--help    Prints this help message.\n"
    "-i,--input   Input JS file path. Its content should be a valid "
    "PaperScript.\n"
    "             If absent or specified as \"--input -\", reads from stdin.\n"
    "-o,--output  Output image file path (required). Supported file extensions "
    "are .png, .svg.\n"
    "-s,--size    Geometry width and height of image. Defaults to "
    "\"640x480\".\n"
    "-I,--image   Pre-load image for document.getElementById(id) in the format "
    "\"id=path\"\n"
    "             (or \"path\", where id defaults to the file stem). Can be "
    "repeated.\n"
    "             Also supports --img:<id>=<path> syntax.\n"
    "--verbose    Enable verbose debug logging.\n";

static const char *match_opt_arg(int argc, char **argv, int *idx,
                                 const char *short_opt, const char *long_opt) {
  const char *arg = argv[*idx];
  size_t long_len = strlen(long_opt);
  if (strcmp(arg, short_opt) == 0 || strcmp(arg, long_opt) == 0) {
    if (*idx + 1 < argc) {
      return argv[++(*idx)];
    }
    return NULL;
  }
  if (strncmp(arg, long_opt, long_len) == 0 && arg[long_len] == '=') {
    return arg + long_len + 1;
  }
  return NULL;
}

typedef struct {
  char *id;
  char *path;
} owned_image_spec_t;

typedef struct {
  owned_image_spec_t *items;
  size_t count;
  size_t cap;
} image_list_t;

static bool image_list_add(image_list_t *list, const char *spec) {
  char *id = NULL;
  char *path = NULL;
  bool ok = false;

  if (list->count == list->cap) {
    size_t new_cap = list->cap == 0 ? 8u : list->cap * 2u;
    owned_image_spec_t *n = (owned_image_spec_t *)realloc(
        list->items, new_cap * sizeof(owned_image_spec_t));
    if (!n) goto cleanup;
    list->items = n;
    list->cap = new_cap;
  }

  const char *eq = strchr(spec, '=');
  if (eq != NULL) {
    size_t id_len = (size_t)(eq - spec);
    id = (char *)malloc(id_len + 1u);
    if (!id) goto cleanup;
    memcpy(id, spec, id_len);
    id[id_len] = '\0';
    path = strdup(eq + 1);
    if (!path) goto cleanup;
  } else {
    const char *slash = strrchr(spec, '/');
    const char *base = slash ? slash + 1 : spec;
    const char *dot = strrchr(base, '.');
    size_t stem_len = dot ? (size_t)(dot - base) : strlen(base);
    id = (char *)malloc(stem_len + 1u);
    if (!id) goto cleanup;
    memcpy(id, base, stem_len);
    id[stem_len] = '\0';
    path = strdup(spec);
    if (!path) goto cleanup;
  }

  list->items[list->count].id = id;
  list->items[list->count].path = path;
  list->count++;
  id = NULL;
  path = NULL;
  ok = true;

cleanup:
  free(path);
  free(id);
  return ok;
}

static void image_list_free(image_list_t *list) {
  for (size_t i = 0; i < list->count; i++) {
    free(list->items[i].id);
    free(list->items[i].path);
  }
  free(list->items);
  list->items = NULL;
  list->count = 0;
  list->cap = 0;
}

static bool has_svg_extension(const char *path) {
  size_t len = strlen(path);
  return len >= 4 && strcmp(path + len - 4, ".svg") == 0;
}

static bool file_exists(const char *path) {
  struct stat st;
  return stat(path, &st) == 0;
}

static char *read_all_stream(FILE *fp) {
  size_t cap = 4096u;
  size_t len = 0;
  char *buf = (char *)malloc(cap);
  if (!buf) return NULL;
  size_t n;
  while ((n = fread(buf + len, 1u, cap - len - 1u, fp)) > 0) {
    len += n;
    if (cap - len - 1u == 0) {
      cap *= 2u;
      char *nb = (char *)realloc(buf, cap);
      if (!nb) {
        free(buf);
        return NULL;
      }
      buf = nb;
    }
  }
  buf[len] = '\0';
  return buf;
}

typedef struct {
  const char *output_path;
  bool write_failed;
} draw_ctx_t;

static void on_draw_callback(qps_canvas_t *cvs, void *user_data) {
  draw_ctx_t *dc = (draw_ctx_t *)user_data;
  if (!has_svg_extension(dc->output_path)) {
    if (!qps_canvas_write(cvs, dc->output_path)) {
      qps_log_error("Failed to write image file: %s", dc->output_path);
      dc->write_failed = true;
    }
  }
}

static bool run_compiler(FILE *input, const char *output_path, int width,
                         int height, const image_list_t *images) {
  bool ok = false;
  bool qps_initialized = false;
  char *source = NULL;
  qps_image_spec_t *specs = NULL;
  char *svg = NULL;
  FILE *out = NULL;
  qps_t qps = {0};
  JSValue canvas = JS_UNDEFINED;
  JSValue scope = JS_UNDEFINED;
  JSValue code = JS_UNDEFINED;

  for (size_t i = 0; i < images->count; i++) {
    if (!file_exists(images->items[i].path)) {
      qps_log_error("Image file does not exist: %s", images->items[i].path);
      goto cleanup;
    }
  }

  source = read_all_stream(input);
  if (!source) {
    qps_log_error("Failed to read input");
    goto cleanup;
  }

  if (!qps_init(&qps)) {
    qps_log_error("Failed to initialize QuickPS");
    goto cleanup;
  }
  qps_initialized = true;
  JS_SetMaxStackSize(qps.rt, 2u * 1024u * 1024u);

  if (images->count > 0) {
    specs = (qps_image_spec_t *)malloc(images->count * sizeof(qps_image_spec_t));
    if (!specs) {
      qps_log_error("Out of memory");
      goto cleanup;
    }
    for (size_t i = 0; i < images->count; i++) {
      specs[i].id = images->items[i].id;
      specs[i].path = images->items[i].path;
    }
  }

  draw_ctx_t dc = {output_path, false};
  qps_scope_config_t cfg = {
      .width = width,
      .height = height,
      .images = specs,
      .image_count = images->count,
      .on_draw = on_draw_callback,
      .on_draw_user_data = &dc,
  };

  if (!qps_define_scope(&qps, &cfg, &canvas) ||
      !qps_setup(&qps, canvas, &scope) ||
      !qps_compile(&qps, source, &code) ||
      !qps_execute(&qps, scope, code)) {
    qps_dump_error(qps.ctx, stderr);
    goto cleanup;
  }

  if (dc.write_failed) {
    goto cleanup;
  }

  if (has_svg_extension(output_path)) {
    if (!qps_export_svg(&qps, scope, &svg)) {
      qps_dump_error(qps.ctx, stderr);
      goto cleanup;
    }
    out = fopen(output_path, "wb");
    if (!out) {
      qps_log_error("Failed to open output file: %s", output_path);
      goto cleanup;
    }
    fputs(svg, out);
  }

  ok = true;

cleanup:
  if (out) fclose(out);
  free(svg);
  if (qps_initialized) {
    JS_FreeValue(qps.ctx, code);
    JS_FreeValue(qps.ctx, scope);
    qps_terminate(&qps);
  }
  free(specs);
  free(source);
  return ok;
}

int main(int argc, char **argv) {
  int width = 640;
  int height = 480;
  const char *input_path = "-";
  const char *output_path = NULL;
  image_list_t images = {0};

  for (int i = 1; i < argc; i++) {
    const char *arg = argv[i];
    const char *val = NULL;

    if (strncmp(arg, "--img:", 6) == 0) {
      image_list_add(&images, arg + 6);
    } else if (strcmp(arg, "-h") == 0 || strcmp(arg, "--help") == 0) {
      fputs(kUsage, stdout);
      image_list_free(&images);
      return EXIT_SUCCESS;
    } else if (strcmp(arg, "--verbose") == 0) {
      qps_log_set_level(QPS_LOG_DEBUG);
    } else if ((val = match_opt_arg(argc, argv, &i, "-i", "--input")) != NULL) {
      input_path = val;
    } else if ((val = match_opt_arg(argc, argv, &i, "-o", "--output")) !=
               NULL) {
      output_path = val;
    } else if ((val = match_opt_arg(argc, argv, &i, "-I", "--image")) != NULL) {
      image_list_add(&images, val);
    } else if ((val = match_opt_arg(argc, argv, &i, "-s", "--size")) != NULL) {
      if (!(sscanf(val, "%dx%d", &width, &height) == 2 && width > 0 &&
            height > 0 && width <= QPS_MAX_CANVAS_DIM &&
            height <= QPS_MAX_CANVAS_DIM)) {
        fputs(kUsage, stdout);
        image_list_free(&images);
        return EXIT_SUCCESS;
      }
    } else {
      fputs(kUsage, stdout);
      image_list_free(&images);
      return EXIT_SUCCESS;
    }
  }

  if (output_path == NULL || output_path[0] == '\0') {
    qps_log_error("Output file path (-o, --output) is required.");
    image_list_free(&images);
    return EXIT_FAILURE;
  }

  bool ok = false;
  if (strcmp(input_path, "-") == 0) {
    ok = run_compiler(stdin, output_path, width, height, &images);
  } else {
    FILE *fp = fopen(input_path, "rb");
    if (!fp) {
      qps_log_error("Failed to open input file: %s", input_path);
      image_list_free(&images);
      return EXIT_FAILURE;
    }
    ok = run_compiler(fp, output_path, width, height, &images);
    fclose(fp);
  }

  image_list_free(&images);
  return ok ? EXIT_SUCCESS : EXIT_FAILURE;
}
