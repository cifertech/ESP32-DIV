#pragma once
// TouchMap.h — pure, host-testable helpers for XPT2046 touch coordinate
// mapping and calibration validation. No Arduino dependencies so the host
// test suite (tests/test_touch.cpp) can compile this file directly.

#include <stdint.h>

// XPT2046 is a 12-bit ADC: raw readings live in [0, 4095].
static constexpr int TOUCH_RAW_MIN = 0;
static constexpr int TOUCH_RAW_MAX = 4095;

// Map one raw touch axis onto the screen axis.
// - Clamps the raw reading into the calibrated input range so out-of-range
//   samples cannot push the result off-screen.
// - Handles reversed axes (inMin > inMax) — used by non-CYD boards where
//   the Y axis is stored swapped.
// - Returns outMin when the calibrated range is degenerate (inMin == inMax)
//   instead of dividing by zero.
static inline int touchMapAxis(int raw, int inMin, int inMax, int outMin, int outMax) {
  if (inMin == inMax) {
    return outMin;
  }
  const int lo = inMin < inMax ? inMin : inMax;
  const int hi = inMin < inMax ? inMax : inMin;
  if (raw < lo) raw = lo;
  if (raw > hi) raw = hi;
  // Arduino map() equivalent, safe for reversed input ranges.
  const long num = (long)(raw - inMin) * (long)(outMax - outMin);
  const long den = (long)(inMax - inMin);
  return (int)(outMin + num / den);
}

// Validate a saved calibration range. Values must stay inside the 12-bit
// ADC range and the range must be non-degenerate. Reversed axes
// (min > max) are allowed because non-CYD boards store Y swapped.
static inline bool touchCalibrationValid(int xMin, int xMax, int yMin, int yMax) {
  if (xMin < TOUCH_RAW_MIN || xMax < TOUCH_RAW_MIN ||
      yMin < TOUCH_RAW_MIN || yMax < TOUCH_RAW_MIN) {
    return false;
  }
  if (xMin > TOUCH_RAW_MAX || xMax > TOUCH_RAW_MAX ||
      yMin > TOUCH_RAW_MAX || yMax > TOUCH_RAW_MAX) {
    return false;
  }
  if (xMin == xMax || yMin == yMax) {
    return false;
  }
  return true;
}
