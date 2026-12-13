#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace ir_macro {
constexpr size_t kMaxSteps = 16;
constexpr size_t kNameSize = 40;
constexpr uint32_t kMaxDelayMs = 60000;
struct Step { char name[kNameSize]; uint32_t delayMs; };
enum class LineResult { Empty, Step, Invalid };

// Syntax: ir_filename.bin delay_ms. Only a base name is accepted; no paths.
inline LineResult parseLine(const char* p, Step& out) {
  if (!p) return LineResult::Invalid;
  while (*p == ' ' || *p == '\t') ++p;
  if (!*p || *p == '#') return LineResult::Empty;
  char name[kNameSize]{};
  size_t n = 0;
  while (*p && *p != ' ' && *p != '\t') {
    char c = *p++;
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
          (c >= '0' && c <= '9') || c == '_' || c == '-' || c == '.')) return LineResult::Invalid;
    if (n + 1 >= sizeof(name)) return LineResult::Invalid;
    name[n++] = c;
  }
  if (n < 8 || strncmp(name, "ir_", 3) || strcmp(name + n - 4, ".bin")) return LineResult::Invalid;
  // A period is only allowed in the .bin suffix.
  for (size_t i = 0; i < n - 4; ++i) if (name[i] == '.') return LineResult::Invalid;
  if (*p != ' ' && *p != '\t') return LineResult::Invalid;
  while (*p == ' ' || *p == '\t') ++p;
  if (*p < '0' || *p > '9') return LineResult::Invalid;
  uint32_t delay = 0;
  do {
    const uint32_t digit = (uint32_t)(*p++ - '0');
    if (delay > (kMaxDelayMs - digit) / 10) return LineResult::Invalid;
    delay = delay * 10 + digit;
  } while (*p >= '0' && *p <= '9');
  while (*p == ' ' || *p == '\t') ++p;
  if (*p && *p != '#') return LineResult::Invalid;
  memcpy(out.name, name, sizeof(name));
  out.delayMs = delay;
  return LineResult::Step;
}
} // namespace ir_macro
