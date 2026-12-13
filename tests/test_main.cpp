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
#include "FoxHunt.h"
#include "shared.h"   // board selection: BOARD_ESP32_DIV_V2 etc.
#include "I2cBus.h"
#include "Eapol.h"
#include "OuiLookup.h"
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

// ── FoxHunt ────────────────────────────────────────────────────────────
// Ported from ESP32Marauder (MIT). The helpers are small, but each one has a
// failure mode that is silent in the field: a bad parse makes every packet
// match, a wrong staleness test hides a target that has gone, and a missing
// hysteresis makes the display flicker while walking.
static void testFoxHunt() {
  uint8_t mac[6] = {0, 0, 0, 0, 0, 0};

  // Accepted spellings, all meaning the same address.
  const uint8_t want[6] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF};
  CHECK(foxhunt::parseMac("AA:BB:CC:DD:EE:FF", mac));
  CHECK(std::memcmp(mac, want, 6) == 0);
  CHECK(foxhunt::parseMac("aa-bb-cc-dd-ee-ff", mac));
  CHECK(std::memcmp(mac, want, 6) == 0);
  CHECK(foxhunt::parseMac("aabbccddeeff", mac));
  CHECK(std::memcmp(mac, want, 6) == 0);

  // Single-digit groups still count as hex digits.
  CHECK(foxhunt::parseMac("a:b:c:d:e:f:1:2:3:4:5:6", mac));
  const uint8_t shortGroups[6] = {0xAB, 0xCD, 0xEF, 0x12, 0x34, 0x56};
  CHECK(std::memcmp(mac, shortGroups, 6) == 0);

  // Rejections must leave the output untouched, so a half-parsed value can
  // never be used as a target.
  uint8_t sentinel[6] = {9, 9, 9, 9, 9, 9};
  CHECK(!foxhunt::parseMac(nullptr, sentinel));
  CHECK(!foxhunt::parseMac("", sentinel));
  CHECK(!foxhunt::parseMac("AA:BB:CC", sentinel));               // too short
  CHECK(!foxhunt::parseMac("AA:BB:CC:DD:EE:FF:00", sentinel));   // too long
  CHECK(!foxhunt::parseMac("GG:BB:CC:DD:EE:FF", sentinel));      // not hex
  CHECK(!foxhunt::parseMac("AA:BB-CC:DD:EE:FF", sentinel));      // mixed sep
  CHECK(!foxhunt::parseMac("AA BB CC DD EE FF", sentinel));      // spaces
  CHECK(!foxhunt::parseMac("1:2:3:4:5:6", sentinel));            // 3 bytes only
  CHECK(!foxhunt::parseMac("FF:FF:FF:FF:FF:FF", sentinel));      // broadcast
  CHECK(!foxhunt::parseMac("00:00:00:00:00:00", sentinel));      // null MAC
  for (int i = 0; i < 6; i++) CHECK_EQ(sentinel[i], 9);

  // Marauder helpers.
  uint8_t a[6] = {1, 2, 3, 4, 5, 6}, b[6] = {1, 2, 3, 4, 5, 6};
  CHECK(foxhunt::macMatches(a, b));
  b[5] = 7;
  CHECK(!foxhunt::macMatches(a, b));             // last octet matters
  CHECK(!foxhunt::macMatches(nullptr, b));
  CHECK(!foxhunt::macMatches(a, nullptr));

  CHECK(foxhunt::targetIsStale(10000, 5000, 3000));
  CHECK(!foxhunt::targetIsStale(6000, 5000, 3000));
  CHECK(!foxhunt::targetIsStale(8000, 5000, 3000));          // boundary
  CHECK(!foxhunt::targetIsStale(5, 0xFFFFFF00u, 3000));      // millis wrap

  CHECK_EQ(foxhunt::nextChannel(1, 11), 2);
  CHECK_EQ(foxhunt::nextChannel(11, 11), 1);                 // wraps to 1
  CHECK_EQ(foxhunt::nextChannel(0, 11), 1);
  CHECK_EQ(foxhunt::nextChannel(5, 0), 0);                   // no channels

  // Trend hysteresis: 2 dB of wobble is noise, 3 dB is a real move.
  CHECK(foxhunt::trendFrom(-70, -50) == foxhunt::Trend::Warmer);
  CHECK(foxhunt::trendFrom(-50, -70) == foxhunt::Trend::Colder);
  CHECK(foxhunt::trendFrom(-70, -71) == foxhunt::Trend::Same);
  CHECK(foxhunt::trendFrom(-70, -68) == foxhunt::Trend::Same);
  CHECK(foxhunt::trendFrom(0, -50) == foxhunt::Trend::Cold);

  // Bar count is monotonic in signal strength and bounded.
  CHECK_EQ(foxhunt::rssiBars(-30), 4);
  CHECK_EQ(foxhunt::rssiBars(-65), 3);
  CHECK_EQ(foxhunt::rssiBars(-75), 2);
  CHECK_EQ(foxhunt::rssiBars(-85), 1);
  CHECK_EQ(foxhunt::rssiBars(-95), 0);
  CHECK_EQ(foxhunt::rssiBars(0), 0);
  for (int rssi = -100; rssi <= 0; rssi++) {
    const uint8_t bars = foxhunt::rssiBars((int8_t)rssi);
    CHECK(bars <= 4);
  }

  CHECK(foxhunt::isClose(-50));
  CHECK(!foxhunt::isClose(-60));
}

// ── I2CBus ─────────────────────────────────────────────────────────────
// Board revisions move the PCF8574 expander between pin pairs. Wire.begin()
// with no arguments uses the core default, and an address scan then runs on
// that bus -- so an expander on other pins is invisible however long the scan
// is. These checks pin the resolution order that makes the scan meaningful.
static void testI2cBus() {
  i2cbus::PinPair pairs[PCF8574_MAX_CANDIDATES];
  const uint8_t n = i2cbus::candidatePins(pairs);

  CHECK(n >= 1);
  CHECK(n <= PCF8574_MAX_CANDIDATES);
  CHECK_EQ(i2cbus::candidateCount(), n);

  // At least one candidate must be the core default, so a board with no
  // declared pairs (and every board whose expander is on the default pins)
  // still gets a bus. Without this, "fixing pins" would break working boards.
  bool haveDefault = false;
  for (uint8_t i = 0; i < n; i++) {
    if (pairs[i].sda == i2cbus::kUnsetPin && pairs[i].scl == i2cbus::kUnsetPin) {
      haveDefault = true;
    }
  }
  CHECK(haveDefault);

  // No duplicate pairs: each repeat costs a timeout and logs the same failure
  // twice, which reads as two broken buses.
  for (uint8_t i = 0; i < n; i++) {
    for (uint8_t j = i + 1; j < n; j++) {
      CHECK(!i2cbus::samePair(pairs[i], pairs[j]));
    }
  }

  // V2 declares 8/9 first (the V2.1 wiring) and falls back to the default.
  // This is the actual regression the change exists to prevent: on V2 the
  // first candidate must be 8/9, and the default must still be present.
#if defined(BOARD_ESP32_DIV_V2)
  CHECK(n >= 2);
  CHECK_EQ(pairs[0].sda, 8);
  CHECK_EQ(pairs[0].scl, 9);
#endif

  CHECK(i2cbus::shouldStopScan(true));
  CHECK(!i2cbus::shouldStopScan(false));

  CHECK(i2cbus::samePair({8, 9}, {8, 9}));
  CHECK(!i2cbus::samePair({8, 9}, {9, 8}));
  CHECK(!i2cbus::samePair({8, 9}, {-1, -1}));
}

// ── OuiLookup ──────────────────────────────────────────────────────────
// Vendor lookup exists to put a manufacturer next to a MAC. The tricky part is
// not the lookup, it is the CSV: IEEE names contain commas inside quotes, and
// a naive split shifts every column by one, which looks up the wrong
// assignment and confidently returns the wrong vendor.
// ── Eapol ─────────────────────────────────────────────────────────────
// Frames are built here rather than pasted as byte blobs so the one field the
// test is about is visible at the call site. The layout follows a real QoS
// data frame from an AP as radiotap delivers it.
static void buildKeyFrame(uint8_t* buf, size_t& len, uint16_t keyInfo,
                          bool qos = true, uint8_t descriptor = 2) {
  memset(buf, 0, 128);
  // Frame control: version 0, type 2 (data), subtype 8 (QoS data) => 0x0088.
  // Stored big-endian, as it appears on the wire.
  const uint16_t fc = qos ? 0x0088 : 0x0008;
  buf[0] = (uint8_t)(fc >> 8);
  buf[1] = (uint8_t)(fc & 0xFF);
  // addr1 receiver (the AP), addr2 transmitter, addr3 BSSID.
  for (int i = 0; i < 6; i++) buf[4 + i] = (uint8_t)(0xA0 + i);
  for (int i = 0; i < 6; i++) buf[10 + i] = (uint8_t)(0xB0 + i);
  for (int i = 0; i < 6; i++) buf[16 + i] = (uint8_t)(0xA0 + i);
  const size_t hdr = qos ? eapol::kQosHeaderLen : eapol::kDataHeaderLen;
  // LLC/SNAP with EtherType 0x888E.
  memcpy(buf + hdr, eapol::kSnap, eapol::kSnapLen);
  uint8_t* e = buf + hdr + eapol::kSnapLen;
  e[0] = 2;              // EAPOL version
  e[1] = 3;              // type: EAPOL-Key
  e[2] = 0x00; e[3] = 0x5F;  // body length 95
  e[4] = descriptor;     // RSN key descriptor
  e[5] = (uint8_t)(keyInfo >> 8);
  e[6] = (uint8_t)(keyInfo & 0xFF);
  e[7] = 0x00; e[8] = 0x10;  // key length
  for (int i = 0; i < 8; i++) e[9 + i] = (uint8_t)(0x11 + i);  // replay counter
  for (int i = 17; i < 17 + 32; i++) e[i] = 0x5A;              // nonce
  len = hdr + eapol::kSnapLen + 4 + 95;
}

static void testEapol() {
  uint8_t buf[128];
  size_t len = 0;
  eapol::KeyFrame f;

  // The four messages, distinguished only by Key Information bits.
  // M1: Ack, no MIC. M2: MIC, no Ack. M3: Ack+MIC+Install. M4: MIC+Install.
  buildKeyFrame(buf, len, 0x008A);
  CHECK(eapol::parseKeyFrame(buf, len, f));
  CHECK_EQ(f.message, 1);

  buildKeyFrame(buf, len, 0x010A);
  CHECK(eapol::parseKeyFrame(buf, len, f));
  CHECK_EQ(f.message, 2);

  buildKeyFrame(buf, len, 0x13CA);
  CHECK(eapol::parseKeyFrame(buf, len, f));
  CHECK_EQ(f.message, 3);

  buildKeyFrame(buf, len, 0x030A);
  CHECK(eapol::parseKeyFrame(buf, len, f));
  CHECK_EQ(f.message, 4);

  // MACs come from the 802.11 header, not the EAPOL body.
  buildKeyFrame(buf, len, 0x010A);
  CHECK(eapol::parseKeyFrame(buf, len, f));
  CHECK_EQ(f.transmitter[0], 0xB0);
  CHECK_EQ(f.receiver[0], 0xA0);

  // QoS frames put the payload 2 bytes later. Parsing a QoS frame with the
  // non-QoS offset is the classic silent-miss bug, so check both paths.
  buildKeyFrame(buf, len, 0x010A, /*qos=*/false);
  CHECK(eapol::parseKeyFrame(buf, len, f));
  CHECK_EQ(f.message, 2);
  CHECK_EQ(eapol::dataHeaderLength(0x0008), eapol::kDataHeaderLen);
  CHECK_EQ(eapol::dataHeaderLength(0x0088), eapol::kQosHeaderLen);

  // The filter helper must agree with the parser, or the driver discards the
  // frames the parser is waiting for.
  CHECK(eapol::isDataFrameControl(0x0008));   // data
  CHECK(eapol::isDataFrameControl(0x0088));   // QoS data
  CHECK(!eapol::isDataFrameControl(0x0080));  // beacon (management)
  CHECK(!eapol::isDataFrameControl(0x00C0));  // deauth (management)
  // Type bits: 0 management, 1 control, 2 data. 0x00C8 is a block-ack *request*
  // with type bits 00 (management-ish), so it is not a control frame at all;
  // 0x0094 (type 01) is the real control case.
  CHECK(!eapol::isDataFrameControl(0x0094));  // control (block ack)

  // Not a data frame: a beacon must be rejected, not misparsed.
  buildKeyFrame(buf, len, 0x010A);
  buf[0] = 0x00; buf[1] = 0x80;  // beacon
  CHECK(!eapol::parseKeyFrame(buf, len, f));

  // Null data frames have no body at all.
  buildKeyFrame(buf, len, 0x010A);
  buf[0] = 0x00; buf[1] = 0x48;  // QoS null
  CHECK(!eapol::parseKeyFrame(buf, len, f));

  // Wrong EtherType (ARP, 0x0806) is data but not EAPOL.
  buildKeyFrame(buf, len, 0x010A);
  buf[eapol::kQosHeaderLen + 6] = 0x08;
  buf[eapol::kQosHeaderLen + 7] = 0x06;
  CHECK(!eapol::parseKeyFrame(buf, len, f));

  // EAPOL type 0 (EAP-Packet) is a different protocol on the same EtherType.
  buildKeyFrame(buf, len, 0x010A);
  buf[eapol::kQosHeaderLen + eapol::kSnapLen + 1] = 0;
  CHECK(!eapol::parseKeyFrame(buf, len, f));

  // Descriptor type 3 is not WPA/WPA2.
  buildKeyFrame(buf, len, 0x010A, true, /*descriptor=*/3);
  CHECK(!eapol::parseKeyFrame(buf, len, f));

  // Truncation at every length must be refused, never read out of bounds.
  // This is the check that matters most: monitor-mode captures truncate
  // constantly, and an off-by-one here reads past the buffer.
  buildKeyFrame(buf, len, 0x010A);
  for (size_t cut = 0; cut < eapol::kDataHeaderLen + eapol::kSnapLen + 7; cut++) {
    eapol::KeyFrame tmp;
    memset(&tmp, 0xEE, sizeof(tmp));
    if (eapol::parseKeyFrame(buf, cut, tmp)) {
      std::printf("FAIL: parsed a frame truncated to %zu bytes\n", cut);
      ++g_failures;
    }
    ++g_checks;
  }

  // A null pointer is not a frame.
  CHECK(!eapol::parseKeyFrame(nullptr, 100, f));

  // Key Info combinations that are not handshake messages. 0x0008 alone is
  // M1; 0x0000 has neither Ack nor MIC and belongs to no message.
  buildKeyFrame(buf, len, 0x0000);
  CHECK(!eapol::parseKeyFrame(buf, len, f));

  // Key descriptor version is bits 0-2; 7 is undefined.
  buildKeyFrame(buf, len, 0x008F);  // M1 flags but version 7
  CHECK(!eapol::parseKeyFrame(buf, len, f));

  // ── Tracker ──
  eapol::Tracker t;
  t.reset();
  CHECK(!t.crackable());
  CHECK_EQ(t.distinctCount(), 0);

  eapol::KeyFrame m1; m1.message = 1;
  eapol::KeyFrame m2; m2.message = 2;
  eapol::KeyFrame m3; m3.message = 3;
  eapol::KeyFrame m4; m4.message = 4;

  CHECK(t.observe(m1));          // first M1 is new
  CHECK(!t.observe(m1));         // retransmission is not new
  CHECK_EQ(t.distinctCount(), 1);
  CHECK(!t.crackable());         // M1 alone is not crackable

  CHECK(t.observe(m2));
  CHECK_EQ(t.distinctCount(), 2);
  CHECK(t.crackable());          // 1+2 is the canonical pair

  // Counting frames rather than messages would say 2 here; distinct is 2.
  CHECK(!t.observe(m2));         // already seen, so not new
  CHECK_EQ(t.distinctCount(), 2);

  // 2+3 is also crackable, checked from a cleared tracker. reset() must clear
  // the mask, not just the BSSID -- otherwise M2 from the previous block
  // leaks in and this passes for the wrong reason.
  t.reset();
  CHECK(!t.seen(2));
  CHECK(t.observe(m2));
  CHECK(t.observe(m3));
  CHECK(t.crackable());          // 2+3 also sufficient

  // M1 + M4 with no M2/M3 is not crackable.
  t.reset();
  t.observe(m1);
  t.observe(m4);
  CHECK(!t.crackable());
  CHECK_EQ(t.distinctCount(), 2);

  // Out-of-range message numbers are refused.
  t.reset();
  eapol::KeyFrame bad; bad.message = 0;
  CHECK(!t.observe(bad));
  eapol::KeyFrame outOfRange;
  memset(&outOfRange, 0, sizeof(outOfRange));
  outOfRange.message = 5;
  CHECK(!t.observe(outOfRange));
  CHECK_EQ(t.distinctCount(), 0);

  CHECK_EQ(std::strcmp(eapol::messageLabel(2), "M2"), 0);
  CHECK_EQ(std::strcmp(eapol::messageLabel(0), "?"), 0);

  // ── Table: several networks at once ──
  eapol::Table t2;
  t2.reset();
  CHECK_EQ(t2.count(), 0);
  CHECK_EQ(t2.firstCrackable(), -1);

  eapol::KeyFrame f1; f1.message = 1; memset(f1.bssid, 0x01, 6);
  eapol::KeyFrame f2; f2.message = 2; memset(f2.bssid, 0x01, 6);
  eapol::KeyFrame g1; g1.message = 1; memset(g1.bssid, 0x02, 6);

  CHECK_EQ(t2.observe(f1), 0);
  CHECK_EQ(t2.observe(g1), 1);        // a different network gets its own slot
  CHECK_EQ(t2.count(), 2);
  CHECK_EQ(t2.find(f1.bssid), 0);
  CHECK_EQ(t2.find(g1.bssid), 1);
  CHECK_EQ(t2.firstCrackable(), -1);  // neither has M2 yet

  t2.observe(f2);
  CHECK_EQ(t2.firstCrackable(), 0);   // network 1 now has 1+2
  CHECK_EQ(t2.at(0)->mask, 0x03);
  CHECK_EQ(t2.at(0)->frames, 2);
  CHECK(t2.at(1) != nullptr);
  CHECK_EQ(t2.at(1)->mask, 0x01);

  // A frame for an unknown BSSID that is not stored must not crash.
  CHECK(t2.at(99) == nullptr);
  CHECK_EQ(t2.find(nullptr), -1);

  // Overflow past capacity: must keep accepting, never lose the table.
  eapol::Table t3;
  t3.reset();
  eapol::KeyFrame k; k.message = 2;
  for (int i = 0; i < 40; i++) {
    memset(k.bssid, (uint8_t)(0x10 + i), 6);
    const int idx = t3.observe(k);
    CHECK(idx >= 0);
    CHECK((size_t)idx < eapol::Table::kCapacity);
  }
  CHECK_EQ(t3.count(), eapol::Table::kCapacity);  // full, not corrupted
  // The most recent 12 fit; the first 28 were evicted.
  eapol::KeyFrame last; memset(last.bssid, (uint8_t)(0x10 + 39), 6);
  CHECK(t3.find(last.bssid) >= 0);
  eapol::KeyFrame first; memset(first.bssid, 0x10, 6);
  CHECK(t3.find(first.bssid) < 0);

  // Invalid message is refused without creating a slot.
  t3.reset();
  eapol::KeyFrame bogus; bogus.message = 9; memset(bogus.bssid, 0x77, 6);
  CHECK_EQ(t3.observe(bogus), -1);
  CHECK_EQ(t3.count(), 0);
}

static void testOuiLookup() {
  uint32_t prefix = 0;
  char name[oui::kNameMax];

  // The OUI is the first six hex digits. A 48-bit accumulator overflows a
  // uint32_t and discards exactly the bytes wanted, so this is checked with a
  // value whose high bytes are non-zero.
  CHECK(oui::parseMacPrefix("AA:BB:CC:DD:EE:FF", prefix));
  CHECK_EQ(prefix, 0xAABBCC);
  CHECK(oui::parseMacPrefix("aa-bb-cc-dd-ee-ff", prefix));
  CHECK_EQ(prefix, 0xAABBCC);
  CHECK(oui::parseMacPrefix("aabbccddeeff", prefix));
  CHECK_EQ(prefix, 0xAABBCC);

  // A prefix alone, or any non-MAC text, must not produce a vendor.
  CHECK(!oui::parseMacPrefix("AA:BB:CC", prefix));
  CHECK(!oui::parseMacPrefix("AABBCC", prefix));
  CHECK(!oui::parseMacPrefix("AA:BB:CC:DD:EE:FF:00", prefix));
  CHECK(!oui::parseMacPrefix("GG:BB:CC:DD:EE:FF", prefix));
  CHECK(!oui::parseMacPrefix("", prefix));
  CHECK(!oui::parseMacPrefix(nullptr, prefix));

  // Quoted name containing commas (the common IEEE case).
  CHECK(oui::parseCsvLine("MA-L,286FB9,\"Nokia Shanghai Bell Co., Ltd.\",addr",
                          prefix, name, sizeof(name), true));
  CHECK_EQ(prefix, 0x286FB9);
  CHECK(std::strcmp(name, "Nokia Shanghai Bell Co., Ltd.") == 0);

  // Unquoted name.
  CHECK(oui::parseCsvLine("MA-L,08EA44,Extreme Networks Headquarters,addr",
                          prefix, name, sizeof(name), true));
  CHECK(std::strcmp(name, "Extreme Networks Headquarters") == 0);

  // Doubled quotes mean one literal quote.
  CHECK(oui::parseCsvLine("MA-L,123456,\"Acme \"\"Ltd\"\" Inc\",addr",
                          prefix, name, sizeof(name), true));
  CHECK(std::strcmp(name, "Acme \"Ltd\" Inc") == 0);

  // CRLF: the shipped registry export uses it.
  CHECK(oui::parseCsvLine("MA-L,ABCDEF,Vendor Co,addr\r", prefix, name,
                          sizeof(name), true));
  CHECK(std::strcmp(name, "Vendor Co") == 0);

  // MA-M / MA-S assign a sub-range of a 24-bit prefix, so treating them as a
  // flat OUI would be wrong. They are skipped unless explicitly allowed.
  CHECK(!oui::parseCsvLine("MA-M,0A1B2C,\"Some Vendor\",addr", prefix, name,
                           sizeof(name), true));
  CHECK(oui::parseCsvLine("MA-M,0A1B2C,\"Some Vendor\",addr", prefix, name,
                          sizeof(name), false));

  // The header row must not parse as a record.
  CHECK(!oui::parseCsvLine("Registry,Assignment,Organization Name,Organization Address",
                           prefix, name, sizeof(name), false));

  // Assignment must be exactly six hex digits.
  CHECK(!oui::parseCsvLine("MA-L,12345,Name,addr", prefix, name, sizeof(name), true));
  CHECK(!oui::parseCsvLine("MA-L,1234567,Name,addr", prefix, name, sizeof(name), true));

  // Truncation is bounded and always terminated.
  char small[8];
  CHECK(oui::parseCsvLine("MA-L,123456,AVeryLongVendorNameHere,addr",
                          prefix, small, sizeof(small), true));
  CHECK_EQ(std::strlen(small), 7u);

  // Display shortening: raw truncation turned "Technologies" into "Tec",
  // which reads as corruption. Cuts land on word boundaries and are marked.
  char shown[40];
  oui::shortenForDisplay("Fiberhome Telecommunication Technologies Co.,LTD",
                         shown, sizeof(shown), 30);
  CHECK(std::strcmp(shown, "Fiberhome Telecommunication..") == 0);
  oui::shortenForDisplay("Tianjin Changdatong Technology Co.,LTD",
                         shown, sizeof(shown), 24);
  CHECK(std::strcmp(shown, "Tianjin Changdatong..") == 0);
  oui::shortenForDisplay("Extreme Networks Headquarters", shown, sizeof(shown), 30);
  CHECK(std::strcmp(shown, "Extreme Networks Headquarters") == 0);   // fits
  oui::shortenForDisplay("AVeryLongSingleTokenNameHere", shown, sizeof(shown), 12);
  CHECK(std::strcmp(shown, "AVeryLongS..") == 0);                    // no boundary
  oui::shortenForDisplay("", shown, sizeof(shown), 30);
  CHECK_EQ(std::strlen(shown), 0u);
  for (size_t w = 4; w < 50; w++) {
    oui::shortenForDisplay("Fiberhome Telecommunication Technologies Co.,LTD",
                           shown, 12, w);
    CHECK(std::strlen(shown) <= 11);   // never overruns the buffer
  }

  CHECK(oui::equalsIgnoreCase("MA-L", "ma-l"));
  CHECK(!oui::equalsIgnoreCase("MA-L", "MA-M"));
  CHECK(!oui::equalsIgnoreCase("MA-L", "MA-L "));
}

int main() {
  testTouchMapAxis();
  testTouchCalibrationValid();
  testBattery();
  testBleDisplay();
  testWifiHelpers();
  testFoxHunt();
  testI2cBus();
  testOuiLookup();
  testEapol();

  std::printf("%d checks, %d failure(s)\n", g_checks, g_failures);
  return g_failures == 0 ? 0 : 1;
}
