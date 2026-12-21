// Checks for the touch-mapping and deauth-frame changes, built against the
// same pure headers the firmware includes (TouchMap.h, WifiHelpers.h).
//
// The mapping test compares touchMapAxis() against the *original* Arduino
// map() formula the firmware used, so we can prove the change only affects
// out-of-range input.

#include <cassert>
#include <cstdint>
#include <cstring>
#include <cstdio>

#include "TouchMap.h"
#include "WifiHelpers.h"

// The original upstream mapping: Arduino map() with no clamping.
static int upstreamMap(int x, int inMin, int inMax, int outMin, int outMax) {
  return (x - inMin) * (outMax - outMin) / (inMax - inMin) + outMin;
}

struct SettingsLike {
  uint16_t touchXMin, touchXMax, touchYMin, touchYMax;
};
static SettingsLike g;

// Verbatim shape of mapTouchToScreen() after the change.
static void mapTouchToScreen(int16_t rawX, int16_t rawY, int& x, int& y,
                             bool cyd) {
  auto& s = g;
  if (cyd) {
    x = touchMapAxis(rawX, s.touchXMin, s.touchXMax, 0, 239);
    y = touchMapAxis(rawY, s.touchYMin, s.touchYMax, 0, 319);
  } else {
    x = touchMapAxis(rawX, s.touchXMin, s.touchXMax, 0, 239);
    y = touchMapAxis(rawY, s.touchYMax, s.touchYMin, 0, 319);
  }
}

// Verbatim shape of the guarded deauth check.
static bool deauthHit(uint8_t frameCtrl, uint16_t sigLen) {
  uint8_t payload[64] = {0};
  payload[0] = frameCtrl;
  std::memset(payload + 10, 0x11, 6);
  const uint8_t mac[6] = {0x11, 0x11, 0x11, 0x11, 0x11, 0x11};
  return deauthFrameInspectable(sigLen) && payload[0] == 0xC0 &&
         std::memcmp(payload + 10, mac, 6) == 0;
}

int main() {
  int x = 0;
  int y = 0;

  // 1. Degenerate saved calibration: no division by zero, no off-screen
  //    output. This is the crash the upstream code was exposed to.
  g = {500, 500, 700, 700};
  for (int raw = -1000; raw <= 6000; raw += 13) {
    mapTouchToScreen(raw, raw, x, y, false);
    assert(x >= 0 && x <= 239);
    assert(y >= 0 && y <= 319);
  }

  // 2. Inside the calibrated range the new mapping is bit-for-bit identical
  //    to upstream, so existing devices do not need recalibration.
  //    V2 defaults: X 280..3850, Y stored 320..3750 and swapped at map time.
  g = {280, 3850, 320, 3750};
  for (int raw = 320; raw <= 3750; raw += 7) {
    int wx = 0;
    int wy = 0;
    mapTouchToScreen(raw, raw, wx, wy, false);
    assert(wx == upstreamMap(raw, 280, 3850, 0, 239));
    assert(wy == upstreamMap(raw, 3750, 320, 0, 319));
  }

  // 3. Outside the range upstream produced off-screen values; the new code
  //    clamps to the nearest edge instead.
  assert(upstreamMap(0, 3750, 320, 0, 319) > 319 ||
         upstreamMap(0, 3750, 320, 0, 319) < 0);
  mapTouchToScreen(0, 0, x, y, false);
  assert(x == 0);
  assert(y == 319);
  mapTouchToScreen(4095, 4095, x, y, false);
  assert(x == 239);
  assert(y == 0);

  // 4. The CYD profile does not swap Y at map time.
  g = {200, 3700, 240, 3800};
  mapTouchToScreen(200, 240, x, y, true);
  assert(x == 0 && y == 0);
  mapTouchToScreen(3700, 3800, x, y, true);
  assert(x == 239 && y == 319);

  // 5. Deauth detection only inspects frames long enough to hold addr2.
  assert(deauthHit(0xC0, 24));
  assert(deauthHit(0xC0, 16));
  assert(!deauthHit(0xC0, 15));
  assert(!deauthHit(0xC0, 0));
  assert(!deauthHit(0xA0, 24));  // disassociation, not deauthentication

  std::puts("touch mapping + deauth guard: all checks passed");
  return 0;
}
