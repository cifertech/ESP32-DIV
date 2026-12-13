// Host tests for the pure firmware helper headers.
// Build with: g++ -std=c++17 -Wall -Wextra -I../ESP32-DIV test_main.cpp -o spectra_tests
// (run_tests.sh handles this.)
//
// These tests exercise the exact headers the firmware includes, so a
// regression in the bounds/validation logic fails here before any board
// is flashed. They do NOT validate hardware behaviour.

#include <cstdio>
#include <cstring>
#include <string>

#include "Battery.h"
#include "BleDisplay.h"
#include "TouchMap.h"
#include "WifiHelpers.h"

static int g_failures = 0;
static int g_checks = 0;

#define CHECK(cond)                                                       \
  do {                                                                    \
    ++g_checks;                                                           \
    if (!(cond)) {                                                        \
      std::printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond);         \
      ++g_failures;                                                       \
    }                                                                     \
  } while (0)

#define CHECK_EQ(a, b)                                                    \
  do {                                                                    \
    ++g_checks;                                                           \
    const long long _va = (long long)(a);                                 \
    const long long _vb = (long long)(b);                                 \
    if (_va != _vb) {                                                     \
      std::printf("FAIL %s:%d: %s == %s (%lld vs %lld)\n", __FILE__,      \
                  __LINE__, #a, #b, _va, _vb);                            \
      ++g_failures;                                                       \
    }                                                                     \
  } while (0)

// ── TouchMap ───────────────────────────────────────────────────────────
static void testTouchMapAxis() {
  // Midpoint of a normal range maps to the screen midpoint.
  CHECK_EQ(touchMapAxis(2048, 0, 4095, 0, 239), 119);
  CHECK_EQ(touchMapAxis(0, 0, 4095, 0, 239), 0);
  CHECK_EQ(touchMapAxis(4095, 0, 4095, 0, 239), 239);

  // Out-of-range raw samples clamp instead of going off screen.
  CHECK_EQ(touchMapAxis(-500, 200, 3800, 0, 239), 0);
  CHECK_EQ(touchMapAxis(9000, 200, 3800, 0, 239), 239);

  // Reversed axis (V2 stores Y swapped): low raw -> high screen.
  CHECK_EQ(touchMapAxis(200, 3800, 200, 0, 319), 319);
  CHECK_EQ(touchMapAxis(3800, 3800, 200, 0, 319), 0);
  CHECK_EQ(touchMapAxis(1000, 3800, 200, 0, 319), 248);

  // Degenerate calibration cannot divide by zero.
  CHECK_EQ(touchMapAxis(1234, 500, 500, 0, 239), 0);
  CHECK_EQ(touchMapAxis(1234, 0, 0, 10, 20), 10);

  // Every output stays inside the screen for a sweep of noisy raw values
  // and a realistic calibration, both axis orientations.
  for (int raw = -2000; raw <= 6000; raw += 7) {
    const int x = touchMapAxis(raw, 250, 3850, 0, 239);
    const int yRev = touchMapAxis(raw, 3850, 250, 0, 319);
    CHECK(x >= 0 && x <= 239);
    CHECK(yRev >= 0 && yRev <= 319);
  }
}

static void testTouchCalibrationValid() {
  CHECK(touchCalibrationValid(250, 3850, 250, 3850));
  CHECK(touchCalibrationValid(3850, 250, 3850, 250));  // reversed OK
  CHECK(touchCalibrationValid(0, 4095, 0, 4095));

  // Out of the 12-bit ADC range.
  CHECK(!touchCalibrationValid(-1, 3850, 250, 3850));
  CHECK(!touchCalibrationValid(250, 4096, 250, 3850));
  CHECK(!touchCalibrationValid(250, 3850, -1, 3850));
  CHECK(!touchCalibrationValid(250, 3850, 250, 5000));

  // Degenerate spans.
  CHECK(!touchCalibrationValid(250, 250, 250, 3850));
  CHECK(!touchCalibrationValid(250, 3850, 250, 250));
}

// ── Battery ────────────────────────────────────────────────────────────
static void testBattery() {
  CHECK(!batteryVoltageValid(kBatteryVoltageUnknown));
  CHECK(batteryVoltageValid(0.0f));
  CHECK(batteryVoltageValid(4.1f));

  CHECK_EQ(batteryPercent(kBatteryVoltageUnknown), -1);
  CHECK_EQ(batteryPercent(3.00f), 0);
  CHECK_EQ(batteryPercent(4.20f), 100);
  CHECK_EQ(batteryPercent(3.60f), 50);
  CHECK_EQ(batteryPercent(2.00f), 0);    // clamped low
  CHECK_EQ(batteryPercent(9.99f), 100);  // clamped high
}

// ── BleDisplay ─────────────────────────────────────────────────────────
static void testBleDisplay() {
  char out[64];

  const uint8_t data[] = {0xDE, 0xAD, 0x00, 0xBE, 0xEF};
  bleDataHexPrefix(data, sizeof(data), 32, out, sizeof(out));
  // The embedded 0x00 is preserved: the old char* cast stopped at it.
  CHECK(std::strcmp(out, "DE AD 00 BE EF") == 0);

  // Empty / null input produces an empty string, never garbage.
  bleDataHexPrefix(nullptr, 5, 32, out, sizeof(out));
  CHECK(std::strcmp(out, "") == 0);
  bleDataHexPrefix(data, 0, 32, out, sizeof(out));
  CHECK(std::strcmp(out, "") == 0);

  // Truncation appends " ..." and stays inside the buffer.
  bleDataHexPrefix(data, sizeof(data), 2, out, sizeof(out));
  CHECK(std::strcmp(out, "DE AD ...") == 0);

  // Tiny output buffers never overflow or lose the terminator.
  char small[6];
  std::memset(small, 'X', sizeof(small));
  bleDataHexPrefix(data, sizeof(data), 32, small, sizeof(small));
  CHECK(std::strlen(small) <= sizeof(small) - 1);
  CHECK(small[sizeof(small) - 1] == '\0' || std::strlen(small) < sizeof(small));

  char one[1];
  bleDataHexPrefix(data, sizeof(data), 32, one, 1);
  CHECK_EQ(one[0], '\0');
}

// ── WifiHelpers ────────────────────────────────────────────────────────
static void testWifiHelpers() {
  // AP list capacity clamp.
  CHECK_EQ(clampApCount(-1, 28), 0);
  CHECK_EQ(clampApCount(0, 28), 0);
  CHECK_EQ(clampApCount(10, 28), 10);
  CHECK_EQ(clampApCount(150, 28), 28);
  CHECK_EQ(clampApCount(150, 0), 0);

  // Deauth frames: need 0xC0 at offset 0 plus addr2 at offset 10.
  CHECK(!deauthFrameInspectable(0));
  CHECK(!deauthFrameInspectable(10));
  CHECK(!deauthFrameInspectable(15));
  CHECK(deauthFrameInspectable(16));
  CHECK(deauthFrameInspectable(24));

  // Saturating counter never wraps.
  int c = 2147483646;
  saturatingIncrement(c);
  CHECK_EQ(c, 2147483647);
  saturatingIncrement(c);
  CHECK_EQ(c, 2147483647);
  int d = 0;
  saturatingIncrement(d);
  CHECK_EQ(d, 1);

  // EEPROM credential count normalization.
  CHECK_EQ(clampCredCount(-1, 19), 0);
  CHECK_EQ(clampCredCount(0, 19), 0);
  CHECK_EQ(clampCredCount(5, 19), 5);
  CHECK_EQ(clampCredCount(19, 19), 19);
  CHECK_EQ(clampCredCount(20, 19), 19);
  CHECK_EQ(clampCredCount(255, 19), 19);

  // The layout constant itself: 19 records * 64 bytes starting at 32 must
  // end before COUNT_ADDR (1248).
  const int kCredAddr = 32, kCountAddr = 1248, kCredSize = 64;
  const int maxCreds = (kCountAddr - kCredAddr) / kCredSize;
  CHECK_EQ(maxCreds, 19);
  CHECK(kCredAddr + maxCreds * kCredSize <= kCountAddr);
  CHECK(kCredAddr + 20 * kCredSize > kCountAddr);  // old MAX_CREDS overran
}

int main() {
  testTouchMapAxis();
  testTouchCalibrationValid();
  testBattery();
  testBleDisplay();
  testWifiHelpers();

  std::printf("%d checks, %d failure(s)\n", g_checks, g_failures);
  return g_failures == 0 ? 0 : 1;
}
