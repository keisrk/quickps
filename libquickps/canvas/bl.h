#ifndef QUICKPS_CANVAS_BL_H_
#define QUICKPS_CANVAS_BL_H_

#include <blend2d/blend2d.h>

#include "libquickps/status.h"

namespace qps {

/* Production definition of the opaque RenderCtxHandle used by context_ops. */
struct RenderCtxHandle {
  BLContextCore* QPS_NONNULL bl_ctx;
  BLImageCore* QPS_NONNULL bl_surface;
};

/* Zero-overhead stack-allocated RAII wrappers for Blend2D C handles. */

class BlImage {
  BLImageCore core_;

 public:
  BlImage() { bl_image_init(&core_); }
  BlImage(int w, int h, BLFormat fmt) { bl_image_init_as(&core_, w, h, fmt); }
  ~BlImage() { bl_image_destroy(&core_); }
  BlImage(const BlImage&) = delete;
  BlImage& operator=(const BlImage&) = delete;

  BLImageCore* QPS_NONNULL raw() { return &core_; }
  const BLImageCore* QPS_NONNULL raw() const { return &core_; }
};

class BlContext {
  BLContextCore core_;

 public:
  BlContext() { bl_context_init(&core_); }
  explicit BlContext(BLImageCore* QPS_NONNULL img,
                     const BLContextCreateInfo* QPS_NULLABLE cci = nullptr) {
    bl_context_init_as(&core_, img, cci);
  }
  ~BlContext() {
    bl_context_end(&core_);
    bl_context_destroy(&core_);
  }
  BlContext(const BlContext&) = delete;
  BlContext& operator=(const BlContext&) = delete;

  BLContextCore* QPS_NONNULL raw() { return &core_; }
  const BLContextCore* QPS_NONNULL raw() const { return &core_; }
};

class BlPath {
  BLPathCore core_;

 public:
  BlPath() { bl_path_init(&core_); }
  ~BlPath() { bl_path_destroy(&core_); }
  BlPath(const BlPath&) = delete;
  BlPath& operator=(const BlPath&) = delete;

  BLPathCore* QPS_NONNULL raw() { return &core_; }
  const BLPathCore* QPS_NONNULL raw() const { return &core_; }
};

class BlFont {
  BLFontCore core_;

 public:
  BlFont() { bl_font_init(&core_); }
  ~BlFont() { bl_font_destroy(&core_); }
  BlFont(const BlFont&) = delete;
  BlFont& operator=(const BlFont&) = delete;

  BLFontCore* QPS_NONNULL raw() { return &core_; }
  const BLFontCore* QPS_NONNULL raw() const { return &core_; }
};

class BlFontData {
  BLFontDataCore core_;

 public:
  BlFontData() { bl_font_data_init(&core_); }
  ~BlFontData() { bl_font_data_destroy(&core_); }
  BlFontData(const BlFontData&) = delete;
  BlFontData& operator=(const BlFontData&) = delete;

  BLFontDataCore* QPS_NONNULL raw() { return &core_; }
  const BLFontDataCore* QPS_NONNULL raw() const { return &core_; }
};

class BlFontFace {
  BLFontFaceCore core_;

 public:
  BlFontFace() { bl_font_face_init(&core_); }
  ~BlFontFace() { bl_font_face_destroy(&core_); }
  BlFontFace(const BlFontFace&) = delete;
  BlFontFace& operator=(const BlFontFace&) = delete;

  BLFontFaceCore* QPS_NONNULL raw() { return &core_; }
  const BLFontFaceCore* QPS_NONNULL raw() const { return &core_; }
};

class BlArray {
  BLArrayCore core_;

 public:
  explicit BlArray(BLObjectType type) { bl_array_init(&core_, type); }
  ~BlArray() { bl_array_destroy(&core_); }
  BlArray(const BlArray&) = delete;
  BlArray& operator=(const BlArray&) = delete;

  BLArrayCore* QPS_NONNULL raw() { return &core_; }
  const BLArrayCore* QPS_NONNULL raw() const { return &core_; }
};

class BlImageCodec {
  BLImageCodecCore core_;

 public:
  BlImageCodec() { bl_image_codec_init(&core_); }
  ~BlImageCodec() { bl_image_codec_destroy(&core_); }
  BlImageCodec(const BlImageCodec&) = delete;
  BlImageCodec& operator=(const BlImageCodec&) = delete;

  BLImageCodecCore* QPS_NONNULL raw() { return &core_; }
  const BLImageCodecCore* QPS_NONNULL raw() const { return &core_; }
};

class BlGlyphBuffer {
  BLGlyphBufferCore core_;

 public:
  BlGlyphBuffer() { bl_glyph_buffer_init(&core_); }
  ~BlGlyphBuffer() { bl_glyph_buffer_destroy(&core_); }
  BlGlyphBuffer(const BlGlyphBuffer&) = delete;
  BlGlyphBuffer& operator=(const BlGlyphBuffer&) = delete;

  BLGlyphBufferCore* QPS_NONNULL raw() { return &core_; }
  const BLGlyphBufferCore* QPS_NONNULL raw() const { return &core_; }
};

class BlVar {
  BLVarCore core_;

 public:
  BlVar() { bl_var_init_null(&core_); }
  ~BlVar() { bl_var_destroy(&core_); }
  BlVar(const BlVar&) = delete;
  BlVar& operator=(const BlVar&) = delete;

  BLVarCore* QPS_NONNULL raw() { return &core_; }
  const BLVarCore* QPS_NONNULL raw() const { return &core_; }
};

class BlStrokeOptions {
  BLStrokeOptionsCore core_;

 public:
  BlStrokeOptions() { bl_stroke_options_init(&core_); }
  ~BlStrokeOptions() { bl_stroke_options_destroy(&core_); }
  BlStrokeOptions(const BlStrokeOptions&) = delete;
  BlStrokeOptions& operator=(const BlStrokeOptions&) = delete;

  BLStrokeOptionsCore* QPS_NONNULL raw() { return &core_; }
  const BLStrokeOptionsCore* QPS_NONNULL raw() const { return &core_; }
};

}  // namespace qps

#endif  // QUICKPS_CANVAS_BL_H_
