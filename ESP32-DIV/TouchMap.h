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

// Compute the saved calibration range from the four calibration touches.
//
// Sample order is top-left, top-right, bottom-right, bottom-left, so:
//   X direction  is only visible between xs[0] and xs[1] (same row)
//   Y direction  is only visible between ys[1] and ys[2] (same column)
//
// Taking min/max across mixed targets normalises the span and silently throws
// the direction away, which made an inverted panel calibrate "successfully"
// into a wrong mapping (issue #198). This derives the direction instead.
//
// yInvertedOut selects how the Y direction is encoded for the board:
//   false (CYD):      touchYMin < touchYMax when raw Y grows with screen Y
//   true  (non-CYD):  touchYMin > touchYMax encodes the normal direction,
//                     because mapTouchToScreen() passes (YMax, YMin)
struct TouchCalibration {
  int xMin, xMax, yMin, yMax;
  bool valid;
};

static inline TouchCalibration touchCalibrateFromSamples(
    const uint16_t xs[4], const uint16_t ys[4], bool yInvertedOut) {
  TouchCalibration c{0, 0, 0, 0, false};

  const int xLow = xs[0] < xs[1] ? xs[0] : xs[1];
  const int xHigh = xs[0] < xs[1] ? xs[1] : xs[0];
  const int yLow = ys[1] < ys[2] ? ys[1] : ys[2];
  const int yHigh = ys[1] < ys[2] ? ys[2] : ys[1];

  // A degenerate span means the two targets read the same value: the panel is
  // not reporting position and the calibration must be rejected rather than
  // saved as a range that maps everything to one pixel.
  //
  // 40 counts is the hard floor — below it the panel is reporting noise, not
  // position. tools/check_touch_settings.py warns separately at 200 counts,
  // which is the threshold for "usable but unpleasant". Keep this floor at or
  // below that warning so a saved file always passes the host tool.
  constexpr int kMinSpan = 40;  // raw counts
  if ((xHigh - xLow) < kMinSpan || (yHigh - yLow) < kMinSpan) {
    return c;
  }
  if (!touchCalibrationValid(xLow, xHigh, yLow, yHigh)) {
    return c;
  }

  c.xMin = xLow;
  c.xMax = xHigh;

  // `rawYDownward` is true when screen-down increases the raw Y reading.
  const bool rawYDownward = ys[2] > ys[1];
  if (!yInvertedOut) {
    c.yMin = yLow;
    c.yMax = yHigh;
  } else if (rawYDownward) {
    // Normal panel, but the board's map call swaps Y: store min > max.
    c.yMin = yHigh;
    c.yMax = yLow;
  } else {
    // Inverted panel: store min < max so the swapped map call inverts it back.
    c.yMin = yLow;
    c.yMax = yHigh;
  }

  c.valid = true;
  return c;
}
