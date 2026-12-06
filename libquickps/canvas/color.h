#ifndef QUICKPS_CANVAS_COLOR_H_
#define QUICKPS_CANVAS_COLOR_H_

#include <stddef.h>
#include <stdint.h>

namespace qps {

struct Color {
  float r;
  float g;
  float b;
  float a;
};

Color MakeColor(uint32_t rgba);
bool TryParseColor(const char* str, size_t len, Color* out);
bool TryParseColorCstr(const char* str, Color* out);
Color ColorFromString(const char* str);
bool ColorEquals(Color lhs, Color rhs);

}  // namespace qps

#endif  // QUICKPS_CANVAS_COLOR_H_
