#include "libquickps/canvas/font.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "libquickps/canvas/bl.h"
#include "libquickps/canvas/strutil.h"
#include "libquickps/owned.h"

#ifdef __clang__
#pragma clang diagnostic ignored "-Wc23-extensions"
#endif

class DirGuard {
  DIR* dir_;

 public:
  explicit DirGuard(DIR* d) : dir_(d) {}
  ~DirGuard() {
    if (dir_ != nullptr) {
      closedir(dir_);
    }
  }
  DirGuard(const DirGuard&) = delete;
  DirGuard& operator=(const DirGuard&) = delete;
  DIR* get() const { return dir_; }
  bool ok() const { return dir_ != nullptr; }
};

static const uint8_t embedded_fallback_ttf[] = {
#embed "subprojects/blend2d/blend2d-testing/resources/ABeeZee-Regular.ttf"
};

struct qps_font_registry {
  BLFontManagerCore manager;
  BLFontFaceCore fallback_face;
  bool initialized;
  bool fallback_loaded;
  bool dirs_scanned;
  bool all_files_indexed;
  char** unindexed_files;
  size_t unindexed_count;
  size_t unindexed_cap;
};

static qps_font_registry_t g_font_registry;

static bool is_font_extension(const char* path) {
  const char* dot = strrchr(path, '.');
  if (dot == NULL) {
    return false;
  }
  qps::StringView ext = {dot, strlen(dot)};
  return qps::EqualsIgnoreCase(ext, ".ttf") ||
         qps::EqualsIgnoreCase(ext, ".otf") ||
         qps::EqualsIgnoreCase(ext, ".ttc");
}

static bool is_regular_file(const char* path) {
  struct stat st;
  return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

static bool is_directory(const char* path) {
  struct stat st;
  return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

static void push_unindexed_file(qps_font_registry_t* reg, const char* path) {
  if (reg->unindexed_count == reg->unindexed_cap) {
    size_t new_cap = reg->unindexed_cap == 0 ? 64u : reg->unindexed_cap * 2u;
    char** new_arr =
        (char**)realloc(reg->unindexed_files, new_cap * sizeof(char*));
    if (new_arr == NULL) {
      return;
    }
    reg->unindexed_files = new_arr;
    reg->unindexed_cap = new_cap;
  }
  char* dup = strdup(path);
  if (dup != NULL) {
    reg->unindexed_files[reg->unindexed_count++] = dup;
  }
}

static void scan_dir_recursive(qps_font_registry_t* reg, const char* dir_path,
                               int depth) {
  if (depth > 16) {
    return;
  }
  DirGuard dir(opendir(dir_path));
  if (!dir.ok()) {
    return;
  }
  struct dirent* ent;
  while ((ent = readdir(dir.get())) != NULL) {
    if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) {
      continue;
    }
    size_t dlen = strlen(dir_path);
    size_t nlen = strlen(ent->d_name);
    size_t full_len = dlen + 1u + nlen + 1u;
    qps::OwnedBuf<char> full(static_cast<char*>(malloc(full_len)));
    if (!full.ok()) {
      continue;
    }
    snprintf(full.get(), full_len, "%s/%s", dir_path, ent->d_name);
    if (is_directory(full.get())) {
      scan_dir_recursive(reg, full.get(), depth + 1);
    } else if (is_regular_file(full.get()) && is_font_extension(full.get())) {
      push_unindexed_file(reg, full.get());
    }
  }
}

static void scan_root(qps_font_registry_t* reg, const char* root) {
  if (root == NULL || root[0] == '\0') {
    return;
  }
  if (is_regular_file(root)) {
    if (is_font_extension(root)) {
      push_unindexed_file(reg, root);
    }
    return;
  }
  if (is_directory(root)) {
    scan_dir_recursive(reg, root, 0);
  }
}

static void ensure_fallback_loaded(qps_font_registry_t* reg) {
  if (reg->fallback_loaded) {
    return;
  }
  qps::BlFontData font_data;
  if (bl_font_data_create_from_data(font_data.raw(), embedded_fallback_ttf,
                                    sizeof(embedded_fallback_ttf), NULL,
                                    NULL) == BL_SUCCESS) {
    if (bl_font_face_create_from_data(&reg->fallback_face, font_data.raw(),
                                      0) == BL_SUCCESS) {
      bl_font_manager_add_face(&reg->manager, &reg->fallback_face);
      reg->fallback_loaded = true;
    }
  }
}

static void ensure_directories_scanned(qps_font_registry_t* reg) {
  if (reg->dirs_scanned) {
    return;
  }
  reg->dirs_scanned = true;

  scan_root(reg, "/usr/share/fonts");
  scan_root(reg, "/usr/local/share/fonts");

  const char* home = getenv("HOME");
  if (home != NULL && home[0] != '\0') {
    size_t hlen = strlen(home);
    char* p1 = (char*)malloc(hlen + 32u);
    if (p1 != NULL) {
      snprintf(p1, hlen + 32u, "%s/.local/share/fonts", home);
      scan_root(reg, p1);
      snprintf(p1, hlen + 32u, "%s/.fonts", home);
      scan_root(reg, p1);
      free(p1);
    }
  }

  const char* env_path = getenv("QUICKPS_FONT_PATH");
  if (env_path != NULL && env_path[0] != '\0') {
    const char* p = env_path;
    while (*p != '\0') {
      const char* colon = strchr(p, ':');
      size_t len = colon ? (size_t)(colon - p) : strlen(p);
      if (len > 0) {
        char* part = (char*)malloc(len + 1u);
        if (part != NULL) {
          memcpy(part, p, len);
          part[len] = '\0';
          scan_root(reg, part);
          free(part);
        }
      }
      if (colon == NULL) {
        break;
      }
      p = colon + 1;
    }
  }
}

static void normalize_stem(const char* s, size_t len, char* out,
                           size_t out_cap) {
  size_t o = 0;
  for (size_t i = 0; i < len && o + 1u < out_cap; i++) {
    if (qps::IsAsciiAlnum(s[i])) {
      out[o++] = qps::ToLowerAscii(s[i]);
    }
  }
  out[o] = '\0';
}

static void get_file_stem_normalized(const char* path, char* out,
                                     size_t out_cap) {
  const char* slash = strrchr(path, '/');
  const char* base = slash ? slash + 1 : path;
  const char* dot = strrchr(base, '.');
  size_t len = dot ? (size_t)(dot - base) : strlen(base);
  normalize_stem(base, len, out, out_cap);
}

static bool starts_with(const char* str, const char* prefix) {
  size_t plen = strlen(prefix);
  return strncmp(str, prefix, plen) == 0;
}

static bool font_face_is_valid(const BLFontFaceCore* face) {
  BLFontFaceInfo info;
  bl_font_face_get_face_info(face, &info);
  return info.face_type != BL_FONT_FACE_TYPE_NONE;
}

static bool query_single_family(qps_font_registry_t* reg, const char* family,
                                const BLFontQueryProperties* props,
                                BLFontFaceCore* out) {
  size_t fam_len = strlen(family);
  if (bl_font_manager_query_face(&reg->manager, family, fam_len, props, out) ==
      BL_SUCCESS) {
    return true;
  }

  /* Direct path to a .ttf/.otf/.ttc file as family name */
  if (strchr(family, '/') != NULL || is_font_extension(family)) {
    if (is_regular_file(family)) {
      BLFontFaceCore direct_face;
      bl_font_face_init(&direct_face);
      BLFileReadFlags flags = (BLFileReadFlags)(BL_FILE_READ_MMAP_ENABLED |
                                                BL_FILE_READ_MMAP_AVOID_SMALL);
      if (bl_font_face_create_from_file(&direct_face, family, flags) ==
          BL_SUCCESS) {
        bl_font_manager_add_face(&reg->manager, &direct_face);
        bl_font_face_assign_move(out, &direct_face);
        bl_font_face_destroy(&direct_face);
        return true;
      }
      bl_font_face_destroy(&direct_face);
    }
  }

  ensure_directories_scanned(reg);

  /* Tier 2A: stem match */
  char target_stem[128];
  normalize_stem(family, fam_len, target_stem, sizeof(target_stem));
  if (target_stem[0] != '\0' && reg->unindexed_count > 0) {
    bool loaded_candidate = false;
    size_t write_idx = 0;
    for (size_t i = 0; i < reg->unindexed_count; i++) {
      char file_stem[128];
      get_file_stem_normalized(reg->unindexed_files[i], file_stem,
                               sizeof(file_stem));
      if (file_stem[0] != '\0' && (starts_with(file_stem, target_stem) ||
                                   starts_with(target_stem, file_stem))) {
        loaded_candidate |=
            qps_font_registry_register_file(reg, reg->unindexed_files[i]);
        free(reg->unindexed_files[i]);
      } else {
        reg->unindexed_files[write_idx++] = reg->unindexed_files[i];
      }
    }
    reg->unindexed_count = write_idx;
    if (loaded_candidate &&
        bl_font_manager_query_face(&reg->manager, family, fam_len, props,
                                   out) == BL_SUCCESS) {
      return true;
    }
  }

  /* Tier 2B: full scan once */
  if (!reg->all_files_indexed && reg->unindexed_count > 0) {
    for (size_t i = 0; i < reg->unindexed_count; i++) {
      qps_font_registry_register_file(reg, reg->unindexed_files[i]);
      free(reg->unindexed_files[i]);
    }
    reg->unindexed_count = 0;
    reg->all_files_indexed = true;
    if (bl_font_manager_query_face(&reg->manager, family, fam_len, props,
                                   out) == BL_SUCCESS) {
      return true;
    }
  }

  return false;
}

qps_font_registry_t* qps_font_registry_get(void) {
  if (!g_font_registry.initialized) {
    bl_font_manager_init_new(&g_font_registry.manager);
    bl_font_face_init(&g_font_registry.fallback_face);
    g_font_registry.initialized = true;
  }
  return &g_font_registry;
}

bool qps_font_registry_register_file(qps_font_registry_t* reg,
                                     const char* path) {
  if (reg == NULL || path == NULL) {
    return false;
  }
  qps::BlFontData font_data;
  BLFileReadFlags flags = (BLFileReadFlags)(BL_FILE_READ_MMAP_ENABLED |
                                            BL_FILE_READ_MMAP_AVOID_SMALL);
  if (bl_font_data_create_from_file(font_data.raw(), path, flags) !=
      BL_SUCCESS) {
    return false;
  }

  bool added_any = false;
  uint32_t count = bl_font_data_get_face_count(font_data.raw());
  for (uint32_t i = 0; i < count; i++) {
    qps::BlFontFace face;
    if (bl_font_face_create_from_data(face.raw(), font_data.raw(), i) ==
        BL_SUCCESS) {
      if (bl_font_manager_add_face(&reg->manager, face.raw()) == BL_SUCCESS) {
        added_any = true;
      }
    }
  }
  return added_any;
}

bool qps_font_registry_register_memory(qps_font_registry_t* reg,
                                       const void* data, size_t size) {
  if (reg == NULL || data == NULL || size == 0) {
    return false;
  }
  qps::BlFontData font_data;
  if (bl_font_data_create_from_data(font_data.raw(), data, size, NULL, NULL) !=
      BL_SUCCESS) {
    return false;
  }

  bool added_any = false;
  uint32_t count = bl_font_data_get_face_count(font_data.raw());
  for (uint32_t i = 0; i < count; i++) {
    qps::BlFontFace face;
    if (bl_font_face_create_from_data(face.raw(), font_data.raw(), i) ==
        BL_SUCCESS) {
      if (bl_font_manager_add_face(&reg->manager, face.raw()) == BL_SUCCESS) {
        added_any = true;
      }
    }
  }
  return added_any;
}

void qps_font_registry_resolve(qps_font_registry_t* reg,
                               const qps::ParsedFontSpec* spec,
                               BLFontCore* out_font) {
  ensure_fallback_loaded(reg);

  BLFontQueryProperties props;
  props.style = spec->style;
  props.weight = spec->weight;
  props.stretch = spec->stretch;

  static const char* kSansSerifCandidates[7] = {
      "DejaVu Sans", "Liberation Sans", "Noto Sans", "FreeSans",
      "Arial",       "Helvetica",       "ABeeZee",
  };
  static const char* kSerifCandidates[7] = {
      "DejaVu Serif", "Liberation Serif", "Noto Serif",
      "FreeSerif",    "Times New Roman",  "Times",
      "ABeeZee",
  };
  static const char* kMonospaceCandidates[7] = {
      "DejaVu Sans Mono", "Liberation Mono", "Noto Sans Mono", "FreeMono",
      "Courier New",      "Courier",         "ABeeZee",
  };

  qps::BlFontFace resolved_face;

  for (size_t i = 0; i < spec->family_count; i++) {
    qps::StringView fam = {spec->families[i], strlen(spec->families[i])};
    if (qps::EqualsIgnoreCase(fam, "sans-serif") ||
        qps::EqualsIgnoreCase(fam, "system-ui") ||
        qps::EqualsIgnoreCase(fam, "cursive") ||
        qps::EqualsIgnoreCase(fam, "fantasy")) {
      for (size_t c = 0; c < 7; c++) {
        if (query_single_family(reg, kSansSerifCandidates[c], &props,
                                resolved_face.raw())) {
          break;
        }
      }
    } else if (qps::EqualsIgnoreCase(fam, "serif")) {
      for (size_t c = 0; c < 7; c++) {
        if (query_single_family(reg, kSerifCandidates[c], &props,
                                resolved_face.raw())) {
          break;
        }
      }
    } else if (qps::EqualsIgnoreCase(fam, "monospace")) {
      for (size_t c = 0; c < 7; c++) {
        if (query_single_family(reg, kMonospaceCandidates[c], &props,
                                resolved_face.raw())) {
          break;
        }
      }
    } else {
      query_single_family(reg, spec->families[i], &props, resolved_face.raw());
    }

    if (font_face_is_valid(resolved_face.raw())) {
      break;
    }
  }

  if (!font_face_is_valid(resolved_face.raw())) {
    bl_font_face_assign_weak(resolved_face.raw(), &reg->fallback_face);
  }

  bl_font_create_from_face(out_font, resolved_face.raw(), spec->size_px);
}

size_t qps_font_registry_face_count(const qps_font_registry_t* reg) {
  return bl_font_manager_get_face_count(&reg->manager);
}

size_t qps_font_registry_family_count(const qps_font_registry_t* reg) {
  return bl_font_manager_get_family_count(&reg->manager);
}
