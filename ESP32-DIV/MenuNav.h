#pragma once

// Wrap a menu cursor within the active menu's own item count. Safe for negative
// deltas and empty menus; the caller can avoid indexing when count is zero.
inline int wrapMenuIndex(int index, int delta, int count) {
  if (count <= 0) return 0;
  long long next = static_cast<long long>(index) + delta;
  next %= count;
  if (next < 0) next += count;
  return static_cast<int>(next);
}
