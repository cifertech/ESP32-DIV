#pragma once
#include <stddef.h>
#include <stdint.h>

namespace ir_timing {
struct Stats {
  uint32_t totalUs, markTotalUs, spaceTotalUs;
  uint16_t markMinUs, markMaxUs, spaceMinUs, spaceMaxUs;
  size_t marks, spaces;
};
// Captured raw buffers start with a mark; the idle leading gap is removed.
inline Stats analyze(const uint16_t* durations, size_t count) {
  Stats s{};
  if (!durations) return s;
  for (size_t i = 0; i < count; ++i) {
    const uint16_t value = durations[i];
    s.totalUs += value;
    if ((i & 1) == 0) {
      if (!s.marks || value < s.markMinUs) s.markMinUs = value;
      if (value > s.markMaxUs) s.markMaxUs = value;
      s.markTotalUs += value; ++s.marks;
    } else {
      if (!s.spaces || value < s.spaceMinUs) s.spaceMinUs = value;
      if (value > s.spaceMaxUs) s.spaceMaxUs = value;
      s.spaceTotalUs += value; ++s.spaces;
    }
  }
  return s;
}
} // namespace ir_timing
