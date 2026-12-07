#ifndef QUICKPS_CANVAS_FONT_H_
#define QUICKPS_CANVAS_FONT_H_

#include <blend2d/blend2d.h>

#include "libquickps/canvas/font_parse.h"

namespace qps {

struct FontRegistry;

FontRegistry& FontRegistryGet();

bool FontRegistryRegisterFile(FontRegistry& reg, const char* QPS_NULLABLE path);
bool FontRegistryRegisterMemory(FontRegistry& reg,
                                const void* QPS_NULLABLE data, size_t size);

// Resolves `spec` into `out_font` (must already be initialized via
// bl_font_init).
void FontRegistryResolve(FontRegistry& reg, const qps::ParsedFontSpec& spec,
                         BLFontCore& out_font);

size_t FontRegistryFaceCount(const FontRegistry& reg);
size_t FontRegistryFamilyCount(const FontRegistry& reg);

}  // namespace qps

#endif  // QUICKPS_CANVAS_FONT_H_
