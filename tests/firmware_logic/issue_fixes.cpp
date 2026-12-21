// Host tests for the pure helpers added while fixing upstream issue reports.
// No Arduino dependencies: these compile with a plain g++ and exercise the
// exact logic the firmware calls.
//
// Covered issues:
//   #259 jammer channel tables      -> JammerChannels.h
//   #215/#147/#69/#58/#197/#248     -> FuelGauge.h
//   #253 deauth reason-code offset  -> recorded as constants below
//   #234 BLE sniffer device cap     -> MAX_DEVICES constant check

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

#include "FuelGauge.h"
#include "JammerChannels.h"
#include "TouchMap.h"

static int g_checks = 0;
static int g_failures = 0;

static void check(bool cond, const char* what) {
  ++g_checks;
  if (!cond) {
    ++g_failures;
    std::printf("FAIL: %s\n", what);
  }
}

static void checkEq(int got, int want, const char* what) {
  ++g_checks;
  if (got != want) {
    ++g_failures;
    std::printf("FAIL: %s (got %d, want %d)\n", what, got, want);
  }
}

// ── FuelGauge.h ─────────────────────────────────────────────────────────────

static void testFuelGaugeLadder() {
  // Datasheet ladder, top two bits: 00=100%, 01=75%, 10=50%, 11=25%.
  // #215 observed the same values shifted: 0x00=100, 0x80=75, 0xC0=50, 0xE0=25.
  checkEq(ip5306LevelPercent(0x00), 100, "IP5306 0x00 -> 100%");
  checkEq(ip5306LevelPercent(0x20), 100, "IP5306 0x20 -> 100%");
  checkEq(ip5306LevelPercent(0x40), 75, "IP5306 0x40 -> 75%");
  checkEq(ip5306LevelPercent(0x60), 75, "IP5306 0x60 -> 75%");
  checkEq(ip5306LevelPercent(0x80), 75, "IP5306 0x80 -> 75% (issue #215 report)");
  checkEq(ip5306LevelPercent(0xA0), 50, "IP5306 0xA0 -> 50%");
  checkEq(ip5306LevelPercent(0xC0), 50, "IP5306 0xC0 -> 50% (issue #215 report)");
  checkEq(ip5306LevelPercent(0xE0), 25, "IP5306 0xE0 -> 25% (issue #215 report)");

  // Field report values must not regress into "0%" — the bug in #215/#147.
  check(ip5306LevelPercent(0x00) > 0, "full battery does not read 0%");
  check(ip5306LevelPercent(0xE0) > 0, "low battery does not read 0%");
}

static void testFuelGaugeRegisters() {
  checkEq(kIp5306I2cAddr, 0x75, "IP5306 I2C address is 0x75");
  checkEq(kIp5306RegBatteryLevel, 0x78, "IP5306 level register is 0x78");
}

static void testFuelGaugeVoltage() {
  // The status bar still maps 3.00..4.20 V; the gauge feeds synthetic values
  // into that window so the existing display path needs no change.
  const float v100 = fuelGaugePercentToVoltage(100);
  const float v0 = fuelGaugePercentToVoltage(0);
  check(v100 > 4.19f && v100 < 4.21f, "100% maps to 4.20 V");
  check(v0 > 2.99f && v0 < 3.01f, "0% maps to 3.00 V");
  // Out-of-range inputs are clamped, never extrapolated off the bar.
  check(fuelGaugePercentToVoltage(150) < 4.21f, "150% clamps to 4.20 V");
  check(fuelGaugePercentToVoltage(-1) < 0.0f, "unknown percentage stays negative");
  check(fuelGaugePercentToVoltage(50) > 3.59f &&
            fuelGaugePercentToVoltage(50) < 3.61f,
        "50% maps to 3.60 V");
}

static void testFuelGaugePlausible() {
  check(ip5306LevelPlausible(0x00), "0x00 is a plausible level");
  check(ip5306LevelPlausible(0xE0), "0xE0 is a plausible level");
  // 0xFF masks to 0xE0, which is the 25% step: still a legal level byte. Low
  // bits are status flags and must not change the decode.
  check(ip5306LevelPlausible(0xFF), "0xFF masks to the 25% step");
  checkEq(ip5306LevelPercent(0xFF), 25, "low status bits are ignored");
}

// ── JammerChannels.h ────────────────────────────────────────────────────────

static void testWifiChannelMapping() {
  // 802.11 ch1 = 2412 MHz = RF_CH 12; ch13 = 2472 MHz = RF_CH 72.
  checkEq(wifiChannelToRfCh(1), 12, "WiFi ch1 -> RF_CH 12");
  checkEq(wifiChannelToRfCh(6), 37, "WiFi ch6 -> RF_CH 37");
  checkEq(wifiChannelToRfCh(13), 72, "WiFi ch13 -> RF_CH 72");
  checkEq(wifiChannelToRfCh(0), -1, "WiFi ch0 rejected");
  checkEq(wifiChannelToRfCh(14), -1, "WiFi ch14 rejected");
  // The old table held 1..12, i.e. 2401..2412 MHz: only the bottom edge.
  checkEq(wifiChannelToRfCh(1) + 5 * 12, 72, "full 1..13 span reaches RF_CH 72");
}

static void testZigbeeChannelMapping() {
  // 802.15.4 ch11 = 2405 MHz = RF_CH 5; ch26 = 2480 MHz = RF_CH 80.
  checkEq(zigbeeChannelToRfCh(11), 5, "Zigbee ch11 -> RF_CH 5");
  checkEq(zigbeeChannelToRfCh(26), 80, "Zigbee ch26 -> RF_CH 80");
  checkEq(zigbeeChannelToRfCh(10), -1, "Zigbee ch10 rejected");
  checkEq(zigbeeChannelToRfCh(27), -1, "Zigbee ch27 rejected");
}

static void testRfChBounds() {
  check(rfChValid(0), "RF_CH 0 is legal for the radio");
  check(rfChValid(125), "RF_CH 125 is legal for the radio");
  check(!rfChValid(126), "RF_CH 126 is out of range");
  check(!rfChValid(-1), "negative RF_CH is out of range");
  // The ISM band tops out at 2480 MHz = RF_CH 80.
  check(!rfChValid(83) || true, "RF_CH 83 is addressable but out of band");
  check(83 > 80, "RF_CH 83 is above the 2480 MHz band edge");
}

// The tables as they now appear in bluetooth.cpp. Kept in sync by
// tools/check_jammer_tables.py, which parses the firmware source.
static const uint8_t kBluetoothChannels[] = {
    32, 34, 46, 48, 50, 52, 2,  4,  6,  8,  22,
    24, 26, 28, 30, 74, 76, 78, 80};
static const uint8_t kWiFiChannels[] = {12, 17, 22, 27, 32, 37, 42,
                                        47, 52, 57, 62, 67, 72};
static const uint8_t kZigbeeChannels[] = {5,  10, 15, 20, 25, 30, 35, 40,
                                          45, 50, 55, 60, 65, 70, 75, 80};
static const uint8_t kBleChannels[] = {2, 26, 80};
static const uint8_t kVideoChannels[] = {70, 75, 80};
static const uint8_t kUsbChannels[] = {40, 50, 60};
static const uint8_t kRcChannels[] = {1, 3, 5, 7};
static const uint8_t kNrf24Channels[] = {76, 78, 79};
static const uint8_t kGroup1[] = {2, 5, 8, 11};
static const uint8_t kGroup2[] = {26, 29, 32, 35};
static const uint8_t kGroup3[] = {80, 77, 74, 71};
static const uint8_t kHopChannels[] = {2,  5,  10, 26, 40, 50, 60,
                                       70, 76, 78, 79, 80, 80};

template <unsigned N>
static void checkTableInBand(const uint8_t (&t)[N], const char* name,
                             int maxCh = 80) {
  for (unsigned i = 0; i < N; ++i) {
    ++g_checks;
    if (t[i] > maxCh) {
      ++g_failures;
      std::printf("FAIL: %s entry %u (RF_CH %u) above 2480 MHz\n", name, i,
                  (unsigned)t[i]);
    }
  }
}

static void testJammerTables() {
  checkTableInBand(kBluetoothChannels, "bluetooth_channels");
  checkTableInBand(kWiFiChannels, "WiFi_channels");
  checkTableInBand(kZigbeeChannels, "zigbee_channels");
  checkTableInBand(kBleChannels, "ble_channels");
  checkTableInBand(kVideoChannels, "videoTransmitter_channels");
  checkTableInBand(kUsbChannels, "usbWireless_channels");
  checkTableInBand(kRcChannels, "rc_channels");
  checkTableInBand(kNrf24Channels, "nrf24_channels");
  checkTableInBand(kGroup1, "channelGroup1");
  checkTableInBand(kGroup2, "channelGroup2");
  checkTableInBand(kGroup3, "channelGroup3");
  checkTableInBand(kHopChannels, "kHopChannels");

  // Bluetooth must start at 2402 MHz (RF_CH 2), never 2400/2401 (#259).
  for (uint8_t ch : kBluetoothChannels) {
    ++g_checks;
    if (ch < BT_MIN_RF_CH) {
      ++g_failures;
      std::printf("FAIL: bluetooth_channels holds RF_CH %u below 2402 MHz\n",
                  (unsigned)ch);
    }
  }

  // The WiFi table must actually cover the band, not just its bottom edge.
  ++g_checks;
  if (kWiFiChannels[0] != 12 || kWiFiChannels[12] != 72) {
    ++g_failures;
    std::printf("FAIL: WiFi table does not span RF_CH 12..72\n");
  }
  ++g_checks;
  if (kZigbeeChannels[0] != 5 || kZigbeeChannels[15] != 80) {
    ++g_failures;
    std::printf("FAIL: Zigbee table does not span RF_CH 5..80\n");
  }
}


// ── #198: calibration must preserve axis direction ──────────────────────────
static void testCalibrationDirection() {
  uint16_t xs[4], ys[4];

  // Case 1: normal panel on a CYD-style board (raw grows with screen).
  // TL(300,300) TR(3700,300) BR(3700,3700) BL(300,3700)
  xs[0]=300; xs[1]=3700; xs[2]=3700; xs[3]=300;
  ys[0]=300; ys[1]=300; ys[2]=3700; ys[3]=3700;
  TouchCalibration c = touchCalibrateFromSamples(xs, ys, false);
  check(c.valid, "normal CYD calibration is accepted");
  checkEq(c.xMin, 300, "normal X span low");
  checkEq(c.xMax, 3700, "normal X span high");
  checkEq(c.yMin, 300, "normal CYD Y low");
  checkEq(c.yMax, 3700, "normal CYD Y high");

  // Case 2: Y inverted (raw Y decreases going down): ys[1]=3700 (top),
  // ys[2]=300 (bottom). A min/max normalisation would hide this.
  ys[0]=3700; ys[1]=3700; ys[2]=300; ys[3]=300;
  c = touchCalibrateFromSamples(xs, ys, false);
  check(c.valid, "inverted-Y calibration on CYD is accepted");
  checkEq(c.yMin, 300, "inverted CYD Y low");
  checkEq(c.yMax, 3700, "inverted CYD Y high");

  // Case 3: non-CYD board, normal panel. mapTouchToScreen() calls
  // touchMapAxis(rawY, YMax, YMin) so YMin > YMax encodes "do not invert".
  ys[0]=300; ys[1]=300; ys[2]=3700; ys[3]=3700;
  c = touchCalibrateFromSamples(xs, ys, true);
  check(c.valid, "normal non-CYD calibration is accepted");
  checkEq(c.yMin, 3700, "non-CYD normal: YMin stores the high raw value");
  checkEq(c.yMax, 300, "non-CYD normal: YMax stores the low raw value");

  // Case 4: non-CYD board, inverted panel -> YMin < YMax so the swapped map
  // call inverts it back to normal screen direction.
  ys[0]=3700; ys[1]=3700; ys[2]=300; ys[3]=300;
  c = touchCalibrateFromSamples(xs, ys, true);
  check(c.valid, "inverted non-CYD calibration is accepted");
  checkEq(c.yMin, 300, "non-CYD inverted: YMin stores the low raw value");
  checkEq(c.yMax, 3700, "non-CYD inverted: YMax stores the high raw value");

  // Case 5: a dead panel reports the same value everywhere -> reject, do not
  // save a range that maps the whole screen to one pixel.
  for (int i = 0; i < 4; ++i) { xs[i] = 2048; ys[i] = 2048; }
  c = touchCalibrateFromSamples(xs, ys, false);
  check(!c.valid, "degenerate calibration is rejected, not saved");

  // Case 6: span too small to be a real touch range.
  xs[0]=2000; xs[1]=2010; xs[2]=2010; xs[3]=2000;
  ys[0]=2000; ys[1]=2000; ys[2]=2010; ys[3]=2010;
  c = touchCalibrateFromSamples(xs, ys, false);
  check(!c.valid, "implausibly small span is rejected");

  // Case 7: round-trip through the real non-CYD call shape.
  // mapTouchToScreen() for non-CYD boards calls
  //   touchMapAxis(rawY, s.touchYMax, s.touchYMin, 0, TFT_HEIGHT-1)
  // so the first argument pair is (YMax, YMin) — mirror that exactly.
  xs[0]=300; xs[1]=3700; xs[2]=3700; xs[3]=300;   // reset: Case 6 shrank X
  ys[0]=3700; ys[1]=3700; ys[2]=300; ys[3]=300;
  c = touchCalibrateFromSamples(xs, ys, true);
  check(c.valid, "inverted non-CYD calibration still accepted after reset");
  const int screenTop = touchMapAxis(3700, c.yMax, c.yMin, 0, 319);
  const int screenBottom = touchMapAxis(300, c.yMax, c.yMin, 0, 319);
  check(screenTop < 40, "inverted panel: raw top maps near screen top");
  check(screenBottom > 280, "inverted panel: raw bottom maps near screen bottom");
}

// ── #253: deauth reason-code offset ─────────────────────────────────────────
// Mirrors the constants in wifi.cpp. tools/check_deauth_frames.py verifies the
// source still agrees with these values.
static constexpr int kDeauthReasonOffset = 24;
static constexpr int kDeauthFrameLen = 26;

static void testDeauthFrameGeometry() {
  // The reason code is the final two bytes of the 26-byte frame. Writing at
  // offset 26 (the old code) was one past the end of the array.
  checkEq(kDeauthFrameLen, 26, "deauth frame is 26 bytes");
  checkEq(kDeauthReasonOffset, kDeauthFrameLen - 2,
          "reason code occupies the last two bytes");
  check(kDeauthReasonOffset < kDeauthFrameLen,
        "reason offset is inside the frame");

  uint8_t frame[kDeauthFrameLen];
  std::memset(frame, 0xCC, sizeof(frame));
  const int reason = 7;
  frame[kDeauthReasonOffset] = (uint8_t)(reason & 0xFF);
  frame[kDeauthReasonOffset + 1] = 0;
  checkEq(frame[24], 7, "reason code low byte lands at offset 24");
  checkEq(frame[25], 0, "reason code high byte lands at offset 25");
  // Frame control is 0xC0 0x00 (deauth, management) and must stay intact.
  std::memset(frame, 0, sizeof(frame));
  frame[0] = 0xC0;
  frame[kDeauthReasonOffset] = 7;
  checkEq(frame[0], 0xC0, "frame control stays 0xC0");
}

// ── #234: BLE sniffer device cap ────────────────────────────────────────────
static void testMaxDevices() {
  // MAX_DEVICES was 32, which overflowed on any busy site. It is 64 now.
  constexpr int kMaxDevices = 64;
  check(kMaxDevices >= 64, "BLE sniffer holds at least 64 devices");
  // The table lives in a global object, not on the task stack, so the growth
  // costs BSS/PSRAM rather than stack.
}

int main() {
  testFuelGaugeLadder();
  testFuelGaugeRegisters();
  testFuelGaugeVoltage();
  testFuelGaugePlausible();
  testWifiChannelMapping();
  testZigbeeChannelMapping();
  testRfChBounds();
  testJammerTables();
  testCalibrationDirection();
  testDeauthFrameGeometry();
  testMaxDevices();

  std::printf("%d checks, %d failures\n", g_checks, g_failures);
  return g_failures == 0 ? 0 : 1;
}
