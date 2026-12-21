#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Bounded parser for the raw subset of Flipper's text IR format. Parsed
// protocol records, durations over 65535 us and more than 512 timings cannot
// be represented by this firmware's existing saved-capture format.
namespace flipper_ir {
constexpr size_t kMaxTimings = 512;
struct Signal {
  char name[16];
  uint16_t khz;
  uint16_t count;
  uint16_t timings[kMaxTimings];
  bool raw, frequencySeen, dataSeen, invalid;
  void reset() { memset(this, 0, sizeof(*this)); }
};

inline bool decimal(const char*& p, uint32_t& value) {
  if (*p < '0' || *p > '9') return false;
  uint32_t n = 0;
  do {
    unsigned digit = (unsigned)(*p++ - '0');
    if (n > (UINT32_MAX - digit) / 10) return false;
    n = n * 10 + digit;
  } while (*p >= '0' && *p <= '9');
  value = n;
  return true;
}
inline const char* valueOf(const char* line, const char* key) {
  const size_t n = strlen(key);
  if (strncmp(line, key, n) || line[n] != ':') return nullptr;
  line += n + 1;
  while (*line == ' ' || *line == '\t') ++line;
  return line;
}
inline void setName(Signal& s, const char* v) {
  s.reset();
  size_t i = 0;
  while (*v && i + 1 < sizeof(s.name)) {
    char c = *v++;
    s.name[i++] = (c >= 32 && c <= 126) ? c : '_';
  }
  s.name[i] = 0;
  if (!i) s.invalid = true;
}
inline void field(Signal& s, const char* line) {
  const char* p;
  if ((p = valueOf(line, "type"))) {
    s.raw = strcmp(p, "raw") == 0;
  } else if ((p = valueOf(line, "frequency"))) {
    uint32_t hz = 0;
    if (s.frequencySeen || !decimal(p, hz) || *p || hz < 20000 || hz > 100000 || hz % 1000) s.invalid = true;
    else s.khz = (uint16_t)(hz / 1000);
    s.frequencySeen = true;
  } else if ((p = valueOf(line, "data"))) {
    if (s.dataSeen) { s.invalid = true; return; }
    s.dataSeen = true;
    while (*p) {
      while (*p == ' ' || *p == '\t') ++p;
      if (!*p) break;
      uint32_t us = 0;
      if (!decimal(p, us) || us == 0 || us > 65535 || s.count == kMaxTimings || (*p && *p != ' ' && *p != '\t')) {
        s.invalid = true; return;
      }
      s.timings[s.count++] = (uint16_t)us;
    }
  }
}
inline bool valid(const Signal& s) {
  return s.name[0] && s.raw && s.frequencySeen && s.dataSeen && !s.invalid && s.count > 0;
}
} // namespace flipper_ir
