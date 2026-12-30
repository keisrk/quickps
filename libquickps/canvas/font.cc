#include "libquickps/canvas/font.h"

#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "libquickps/canvas/bl.h"
#include "libquickps/canvas/strutil.h"

#ifdef __clang__
#pragma clang diagnostic ignored "-Wc23-extensions"
#endif

namespace qps {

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

class FontPathBuf {
  char* ptr_;

 public:
  explicit FontPathBuf(char* p) : ptr_(p) {}
  ~FontPathBuf() { free(ptr_); }
  FontPathBuf(const FontPathBuf&) = delete;
  FontPathBuf& operator=(const FontPathBuf&) = delete;
  char* get() const { return ptr_; }
  bool ok() const { return ptr_ != nullptr; }
};
const uint8_t kEmbeddedFallbackTtf[] = {
#embed "subprojects/blend2d/blend2d-testing/resources/ABeeZee-Regular.ttf"
};
FontRegistry g_font_registry;

bool is_font_extension(const char* path) {
  const char* dot = strrchr(path, '.');
  if (dot == nullptr) {
    return false;
  }
  qps::StringView ext = {dot, strlen(dot)};
  return qps::EqualsIgnoreCase(ext, ".ttf") ||
         qps::EqualsIgnoreCase(ext, ".otf") ||
         qps::EqualsIgnoreCase(ext, ".ttc");
}

bool is_regular_file(const char* path) {
  struct stat st;
  return stat(path, &st) == 0 && S_ISREG(st.st_mode);
}

bool is_directory(const char* path) {
  struct stat st;
  return stat(path, &st) == 0 && S_ISDIR(st.st_mode);
}

void FontRegistry::PushUnindexedFile(const char* path) {
  if (unindexed_count_ == unindexed_cap_) {
    size_t new_cap = unindexed_cap_ == 0 ? 64u : unindexed_cap_ * 2u;
    char** new_arr = static_cast<char**>(
        realloc(static_cast<void*>(unindexed_files_), new_cap * sizeof(char*)));
    if (new_arr == nullptr) {
      return;
    }
    unindexed_files_ = new_arr;
    unindexed_cap_ = new_cap;
  }
  char* dup = strdup(path);
  if (dup != nullptr) {
    unindexed_files_[unindexed_count_++] = dup;
  }
}

void FontRegistry::ScanDirRecursive(const char* dir_path, int depth) {
  if (depth > 16) {
    return;
  }
  DirGuard dir(opendir(dir_path));
  if (!dir.ok()) {
    return;
  }
  struct dirent* ent;
  while ((ent = readdir(dir.get())) != nullptr) {
    if (strcmp(ent->d_name, ".") == 0 || strcmp(ent->d_name, "..") == 0) {
      continue;
    }
    size_t dlen = strlen(dir_path);
    size_t nlen = strlen(ent->d_name);
    size_t full_len = dlen + 1u + nlen + 1u;
    FontPathBuf full(static_cast<char*>(malloc(full_len)));
    if (!full.ok()) {
      continue;
    }
    snprintf(full.get(), full_len, "%s/%s", dir_path, ent->d_name);
    if (is_directory(full.get())) {
      ScanDirRecursive(full.get(), depth + 1);
    } else if (is_regular_file(full.get()) && is_font_extension(full.get())) {
      PushUnindexedFile(full.get());
    }
  }
}

void FontRegistry::ScanRoot(const char* root) {
  if (root == nullptr || root[0] == '\0') {
    return;
  }
  if (is_regular_file(root)) {
    if (is_font_extension(root)) {
      PushUnindexedFile(root);
    }
    return;
  }
  if (is_directory(root)) {
    ScanDirRecursive(root, 0);
  }
}

void FontRegistry::EnsureFallbackLoaded() {
  if (fallback_loaded_) {
    return;
  }
  qps::BlFontData font_data;
  if (bl_font_data_create_from_data(font_data.raw(), kEmbeddedFallbackTtf,
                                    sizeof(kEmbeddedFallbackTtf), nullptr,
                                    nullptr) == BL_SUCCESS) {
    if (bl_font_face_create_from_data(&fallback_face_, font_data.raw(), 0) ==
        BL_SUCCESS) {
      bl_font_manager_add_face(&manager_, &fallback_face_);
      fallback_loaded_ = true;
    }
  }
}

void FontRegistry::EnsureDirectoriesScanned() {
  if (dirs_scanned_) {
    return;
  }
  dirs_scanned_ = true;

  ScanRoot("/usr/share/fonts");
  ScanRoot("/usr/local/share/fonts");

  const char* home = getenv("HOME");
  if (home != nullptr && home[0] != '\0') {
    size_t hlen = strlen(home);
    char* p1 = static_cast<char*>(malloc(hlen + 32u));
    if (p1 != nullptr) {
      snprintf(p1, hlen + 32u, "%s/.local/share/fonts", home);
      ScanRoot(p1);
      snprintf(p1, hlen + 32u, "%s/.fonts", home);
      ScanRoot(p1);
      free(p1);
    }
  }

  const char* env_path = getenv("QUICKPS_FONT_PATH");
  if (env_path != nullptr && env_path[0] != '\0') {
    const char* p = env_path;
    while (*p != '\0') {
      const char* colon = strchr(p, ':');
      size_t len = colon ? static_cast<size_t>(colon - p) : strlen(p);
      if (len > 0 && len < 4096u) {
        char* part = static_cast<char*>(malloc(len + 1u));
        if (part != nullptr) {
          memcpy(part, p, len);
          part[len] = '\0';
          ScanRoot(part);
          free(part);
        }
      }
      if (colon == nullptr) {
        break;
      }
      p = colon + 1;
    }
  }
}

void normalize_stem(const char* s, size_t len, char* out, size_t out_cap) {
  size_t o = 0;
  for (size_t i = 0; i < len && o + 1u < out_cap; i++) {
    if (qps::IsAsciiAlnum(s[i])) {
      out[o++] = qps::ToLowerAscii(s[i]);
    }
  }
  out[o] = '\0';
}
void get_file_stem_normalized(const char* path, char* out, size_t out_cap) {
  const char* slash = strrchr(path, '/');
  const char* base = slash ? slash + 1 : path;
  const char* dot = strrchr(base, '.');
  size_t len = dot ? static_cast<size_t>(dot - base) : strlen(base);
  normalize_stem(base, len, out, out_cap);
}
bool starts_with(const char* str, const char* prefix) {
  size_t plen = strlen(prefix);
  return strncmp(str, prefix, plen) == 0;
}

bool font_face_is_valid(const BLFontFaceCore* face) {
  BLFontFaceInfo info;
  bl_font_face_get_face_info(face, &info);
  return info.face_type != BL_FONT_FACE_TYPE_NONE;
}

bool FontRegistry::QuerySingleFamily(const char* family,
                                     const BLFontQueryProperties* props,
                                     BLFontFaceCore* out) {
  size_t fam_len = strlen(family);
  if (bl_font_manager_query_face_cstr(&manager_, family, props, out) ==
      BL_SUCCESS) {
    return true;
  }

  /* Direct path to a .ttf/.otf/.ttc file as
   * family name */
  if (strchr(family, '/') != nullptr || is_font_extension(family)) {
    if (is_regular_file(family)) {
      BLFontFaceCore direct_face;
      bl_font_face_init(&direct_face);
      BLFileReadFlags flags = static_cast<BLFileReadFlags>(
          BL_FILE_READ_MMAP_ENABLED | BL_FILE_READ_MMAP_AVOID_SMALL);
      if (bl_font_face_create_from_file(&direct_face, family, flags) ==
          BL_SUCCESS) {
        bl_font_manager_add_face(&manager_, &direct_face);
        bl_font_face_assign_move(out, &direct_face);
        bl_font_face_destroy(&direct_face);
        return true;
      }
      bl_font_face_destroy(&direct_face);
    }
  }

  EnsureDirectoriesScanned();

  /* Tier 2A: stem match */
  char target_stem[128];
  normalize_stem(family, fam_len, target_stem, sizeof(target_stem));
  if (target_stem[0] != '\0' && unindexed_count_ > 0) {
    bool loaded_candidate = false;
    size_t write_idx = 0;
    for (size_t i = 0; i < unindexed_count_; i++) {
      char file_stem[128];
      get_file_stem_normalized(unindexed_files_[i], file_stem,
                               sizeof(file_stem));
      if (file_stem[0] != '\0' && (starts_with(file_stem, target_stem) ||
                                   starts_with(target_stem, file_stem))) {
        loaded_candidate |= RegisterFile(unindexed_files_[i]);
        free(unindexed_files_[i]);
      } else {
        unindexed_files_[write_idx++] = unindexed_files_[i];
      }
    }
    unindexed_count_ = write_idx;
    if (loaded_candidate && bl_font_manager_query_face_cstr(
                                &manager_, family, props, out) == BL_SUCCESS) {
      return true;
    }
  }

  /* Tier 2B: full scan once */
  if (!all_files_indexed_ && unindexed_count_ > 0) {
    for (size_t i = 0; i < unindexed_count_; i++) {
      RegisterFile(unindexed_files_[i]);
      free(unindexed_files_[i]);
    }
    unindexed_count_ = 0;
    all_files_indexed_ = true;
    if (bl_font_manager_query_face_cstr(&manager_, family, props, out) ==
        BL_SUCCESS) {
      return true;
    }
  }

  return false;
}

FontRegistry& FontRegistry::Get() {
  if (!g_font_registry.initialized_) {
    bl_font_manager_init_new(&g_font_registry.manager_);
    bl_font_face_init(&g_font_registry.fallback_face_);
    g_font_registry.initialized_ = true;
  }
  return g_font_registry;
}

bool FontRegistry::RegisterFile(const char* path) {
  if (path == nullptr) {
    return false;
  }
  qps::BlFontData font_data;
  BLFileReadFlags flags = static_cast<BLFileReadFlags>(
      BL_FILE_READ_MMAP_ENABLED | BL_FILE_READ_MMAP_AVOID_SMALL);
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
      if (bl_font_manager_add_face(&manager_, face.raw()) == BL_SUCCESS) {
        added_any = true;
      }
    }
  }
  return added_any;
}

bool FontRegistry::RegisterMemory(const void* data, size_t size) {
  if (data == nullptr || size == 0) {
    return false;
  }
  qps::BlFontData font_data;
  if (bl_font_data_create_from_data(font_data.raw(), data, size, nullptr,
                                    nullptr) != BL_SUCCESS) {
    return false;
  }

  bool added_any = false;
  uint32_t count = bl_font_data_get_face_count(font_data.raw());
  for (uint32_t i = 0; i < count; i++) {
    qps::BlFontFace face;
    if (bl_font_face_create_from_data(face.raw(), font_data.raw(), i) ==
        BL_SUCCESS) {
      if (bl_font_manager_add_face(&manager_, face.raw()) == BL_SUCCESS) {
        added_any = true;
      }
    }
  }
  return added_any;
}

void FontRegistry::Resolve(const qps::ParsedFontSpec& spec,
                           BLFontCore& out_font) {
  EnsureFallbackLoaded();

  BLFontQueryProperties props;
  props.style = spec.style;
  props.weight = spec.weight;
  props.stretch = spec.stretch;

  static const char* const kSansSerifCandidates[7] = {
      "DejaVu Sans", "Liberation Sans", "Noto Sans", "FreeSans",
      "Arial",       "Helvetica",       "ABeeZee",
  };
  static const char* const kSerifCandidates[7] = {
      "DejaVu Serif", "Liberation Serif", "Noto Serif",
      "FreeSerif",    "Times New Roman",  "Times",
      "ABeeZee",
  };
  static const char* const kMonospaceCandidates[7] = {
      "DejaVu Sans Mono", "Liberation Mono", "Noto Sans Mono", "FreeMono",
      "Courier New",      "Courier",         "ABeeZee",
  };

  qps::BlFontFace resolved_face;

  for (size_t i = 0; i < spec.family_count; i++) {
    qps::StringView fam = {spec.families[i], strlen(spec.families[i])};
    if (qps::EqualsIgnoreCase(fam, "sans-serif") ||
        qps::EqualsIgnoreCase(fam, "system-ui") ||
        qps::EqualsIgnoreCase(fam, "cursive") ||
        qps::EqualsIgnoreCase(fam, "fantasy")) {
      for (const char* cand : kSansSerifCandidates) {
        if (QuerySingleFamily(cand, &props, resolved_face.raw())) {
          break;
        }
      }
    } else if (qps::EqualsIgnoreCase(fam, "serif")) {
      for (const char* cand : kSerifCandidates) {
        if (QuerySingleFamily(cand, &props, resolved_face.raw())) {
          break;
        }
      }
    } else if (qps::EqualsIgnoreCase(fam, "monospace")) {
      for (const char* cand : kMonospaceCandidates) {
        if (QuerySingleFamily(cand, &props, resolved_face.raw())) {
          break;
        }
      }
    } else {
      QuerySingleFamily(spec.families[i], &props, resolved_face.raw());
    }

    if (font_face_is_valid(resolved_face.raw())) {
      break;
    }
  }

  if (!font_face_is_valid(resolved_face.raw())) {
    bl_font_face_assign_weak(resolved_face.raw(), &fallback_face_);
  }

  bl_font_create_from_face(&out_font, resolved_face.raw(), spec.size_px);
}

size_t FontRegistry::face_count() const {
  return bl_font_manager_get_face_count(&manager_);
}

size_t FontRegistry::family_count() const {
  return bl_font_manager_get_family_count(&manager_);
}

}  // namespace qps
