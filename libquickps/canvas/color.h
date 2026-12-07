#ifndef QUICKPS_CANVAS_COLOR_H_
#define QUICKPS_CANVAS_COLOR_H_

#include <stddef.h>
#include <stdint.h>

#include "libquickps/status.h"

namespace qps {

struct Color {
  float r;
  float g;
  float b;
  float a;
};

Color MakeColor(uint32_t rgba);
QPS_NODISCARD bool TryParseColor(const char* QPS_NULLABLE str, size_t len,
                                 Color& out);
QPS_NODISCARD bool TryParseColor(const char* QPS_NULLABLE str, Color& out);
Color ColorFromString(const char* QPS_NULLABLE str);
bool ColorEquals(Color lhs, Color rhs);

}  // namespace qps

#endif  // QUICKPS_CANVAS_COLOR_H_
