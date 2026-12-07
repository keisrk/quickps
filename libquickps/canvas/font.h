#ifndef QUICKPS_CANVAS_FONT_H_
#define QUICKPS_CANVAS_FONT_H_

#include <blend2d/blend2d.h>

#include "libquickps/canvas/font_parse.h"

namespace qps {

class FontRegistry {
  BLFontManagerCore manager_;
  BLFontFaceCore fallback_face_;
  bool initialized_;
  bool fallback_loaded_;
  bool dirs_scanned_;
  bool all_files_indexed_;
  char* QPS_NULLABLE* QPS_NULLABLE unindexed_files_;
  size_t unindexed_count_;
  size_t unindexed_cap_;

  void PushUnindexedFile(const char* QPS_NONNULL path);
  void ScanDirRecursive(const char* QPS_NONNULL dir_path, int depth);
  void ScanRoot(const char* QPS_NULLABLE root);
  void EnsureFallbackLoaded();
  void EnsureDirectoriesScanned();
  bool QuerySingleFamily(const char* QPS_NONNULL family,
                         const BLFontQueryProperties* QPS_NONNULL props,
                         BLFontFaceCore* QPS_NONNULL out);

 public:
  static FontRegistry& Get();

  bool RegisterFile(const char* QPS_NULLABLE path);
  bool RegisterMemory(const void* QPS_NULLABLE data, size_t size);

  // Resolves `spec` into `out_font` (must already be initialized via
  // bl_font_init).
  void Resolve(const qps::ParsedFontSpec& spec, BLFontCore& out_font);

  size_t face_count() const;
  size_t family_count() const;
};

}  // namespace qps

#endif  // QUICKPS_CANVAS_FONT_H_
