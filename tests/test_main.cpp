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
#include "FlipperIR.h"
#include "IrTiming.h"
#include "StationTracker.h"
#include "shared.h"   // board selection: BOARD_ESP32_DIV_V2 etc.
#include "I2cBus.h"
#include "Eapol.h"
#include "OuiLookup.h"
#include "TouchMap.h"
#include "WifiHelpers.h"
#include "WpaHashWriter.h"
#include "KarmaAp.h"
#include "HiddenAp.h"
#include "ProbeFlood.h"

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
  memset(buf, 0, 160);
  // Frame control: version 0, type 2 (data), subtype 8 (QoS data) => 0x0088.
  // IEEE 802.11 frame control is little-endian on the wire.
  const uint16_t fc = qos ? 0x0088 : 0x0008;
  buf[0] = (uint8_t)(fc & 0xFF);
  buf[1] = (uint8_t)(fc >> 8);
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

static void testStationTracker() {
  uint8_t frame[40]{};
  const uint8_t ap[6]={0x10,1,2,3,4,5};
  const uint8_t sta[6]={0x20,6,7,8,9,10};
  memcpy(frame+4,ap,6); memcpy(frame+10,sta,6); memcpy(frame+16,ap,6);
  station_tracker::Event event{};
  for (size_t i=0; i<28; ++i) CHECK(!station_tracker::parse(frame,i,event));
  CHECK(station_tracker::parse(frame,28,event)); CHECK(!event.response);
  CHECK_EQ(event.station[0],0x20); CHECK_EQ(event.bssid[0],0x10);
  station_tracker::Table table; table.reset();
  table.observe(event, 6, 1234);
  CHECK(table.at(0)); CHECK_EQ(table.at(0)->requests,1); CHECK_EQ(table.at(0)->lastSeenMs,1234);
  frame[0]=0x10; memcpy(frame+4,sta,6); memcpy(frame+10,ap,6);
  CHECK(station_tracker::parse(frame,30,event)); CHECK(event.response && event.accepted);
  table.observe(event, 6, 1300); CHECK_EQ(table.at(0)->accepted,1);
  frame[26]=1; CHECK(station_tracker::parse(frame,30,event)); CHECK(!event.accepted);
  table.observe(event, 6, 1400); CHECK_EQ(table.at(0)->rejected,1);
  frame[1]=0x40; CHECK(!station_tracker::parse(frame,30,event)); frame[1]=0;
  frame[22]=1; CHECK(!station_tracker::parse(frame,30,event)); frame[22]=0;
  frame[0]=0x20; memcpy(frame+4,ap,6); memcpy(frame+10,sta,6);
  CHECK(!station_tracker::parse(frame,33,event)); CHECK(station_tracker::parse(frame,34,event)); CHECK(event.reassociation);
  frame[0]=0x80; CHECK(!station_tracker::parse(frame,40,event));
  frame[0]=0; frame[4]|=1; CHECK(!station_tracker::parse(frame,40,event));
  CHECK(!station_tracker::parse(nullptr,40,event));
}

static void testPmkidExtraction() {
  uint8_t buf[160]; size_t len;
  buildKeyFrame(buf, len, 0x008A);
  buf[1] = 0x02; // From DS: transmitter is AP, receiver is station
  const size_t e = eapol::kQosHeaderLen + eapol::kSnapLen;
  buf[e+2]=0; buf[e+3]=117; // 95-byte fixed body plus 22-byte KDE
  buf[e+97]=0; buf[e+98]=22;
  buf[e+99]=0xdd; buf[e+100]=20;
  buf[e+101]=0; buf[e+102]=0x0f; buf[e+103]=0xac; buf[e+104]=4;
  for (int i=0; i<16; ++i) buf[e+105+i]=(uint8_t)(i+1);
  len=e+121;
  eapol::Pmkid found{};
  CHECK(eapol::extractPmkid(buf, len, found));
  CHECK_EQ(found.value[0], 1); CHECK_EQ(found.value[15], 16);
  CHECK_EQ(found.bssid[0], 0xB0); CHECK_EQ(found.station[0], 0xA0);
  for (size_t cut=0; cut<len; ++cut) CHECK(!eapol::extractPmkid(buf, cut, found));
  buf[e+100]=21; CHECK(!eapol::extractPmkid(buf,len,found)); buf[e+100]=20;
  buf[e+104]=5; CHECK(!eapol::extractPmkid(buf,len,found)); buf[e+104]=4;
  buf[e+102]=0; CHECK(!eapol::extractPmkid(buf,len,found)); buf[e+102]=0x0f;
  buf[e+98]=23; CHECK(!eapol::extractPmkid(buf,len,found)); buf[e+98]=22;
  buf[e+3]=116; CHECK(!eapol::extractPmkid(buf,len,found)); buf[e+3]=117;
  buf[e+4]=254; CHECK(!eapol::extractPmkid(buf,len,found)); buf[e+4]=2;
  buf[1]=1; CHECK(!eapol::extractPmkid(buf,len,found)); buf[1]=2;
  buf[4] |= 1; CHECK(!eapol::extractPmkid(buf,len,found)); buf[4] &= 0xfe;
  memset(buf+e+105,0,16); CHECK(!eapol::extractPmkid(buf,len,found));
  CHECK(!eapol::extractPmkid(nullptr, len, found));
}

static void testEapol() {
  uint8_t buf[160];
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

  // Real infrastructure frames use address 1 for To DS and address 2 for
  // From DS. Address 3 is the BSSID only when neither DS bit is set.
  buf[1] = 0x01;
  CHECK(eapol::parseKeyFrame(buf, len, f));
  CHECK_EQ(f.bssid[0], 0xA0);
  buf[1] = 0x02;
  CHECK(eapol::parseKeyFrame(buf, len, f));
  CHECK_EQ(f.bssid[0], 0xB0);
  buf[1] = 0x03;
  CHECK(!eapol::parseKeyFrame(buf, len, f));
  buf[1] = 0x04; // more fragments
  CHECK(!eapol::parseKeyFrame(buf, len, f));
  buf[1] = 0;
  buf[22] = 1; // non-initial fragment
  CHECK(!eapol::parseKeyFrame(buf, len, f));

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
  buf[0] = 0x80; buf[1] = 0x00;  // beacon
  CHECK(!eapol::parseKeyFrame(buf, len, f));

  // Null data frames have no body at all.
  buildKeyFrame(buf, len, 0x010A);
  buf[0] = 0xC8; buf[1] = 0x00;  // QoS null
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

static void testIrTiming() {
  const uint16_t raw[] = {9000, 4500, 560, 560, 600};
  ir_timing::Stats s = ir_timing::analyze(raw, 5);
  CHECK_EQ(s.marks, 3); CHECK_EQ(s.spaces, 2); CHECK_EQ(s.totalUs, 15220);
  CHECK_EQ(s.markMinUs, 560); CHECK_EQ(s.markMaxUs, 9000);
  CHECK_EQ(s.spaceMinUs, 560); CHECK_EQ(s.spaceMaxUs, 4500);
  s = ir_timing::analyze(nullptr, 5); CHECK_EQ(s.totalUs, 0); CHECK_EQ(s.marks, 0);
  s = ir_timing::analyze(raw, 1); CHECK_EQ(s.spaces, 0); CHECK_EQ(s.spaceMinUs, 0);
}

static void testFlipperIr() {
  flipper_ir::Signal s{};
  flipper_ir::setName(s, "Power");
  flipper_ir::field(s, "type: raw");
  flipper_ir::field(s, "frequency: 38000");
  flipper_ir::field(s, "data: 9000 4500 560 65535");
  CHECK(flipper_ir::valid(s));
  CHECK_EQ(s.count, 4); CHECK_EQ(s.khz, 38); CHECK_EQ(s.timings[3], 65535);
  flipper_ir::setName(s, "parsed");
  flipper_ir::field(s, "type: parsed");
  flipper_ir::field(s, "frequency: 38000");
  flipper_ir::field(s, "data: 1 2");
  CHECK(!flipper_ir::valid(s));
  const char* bad[] = {"data: 0", "data: 65536", "data: -1", "data: 1x", "data: 9999999999999", "data: "};
  for (const char* line : bad) {
    flipper_ir::setName(s, "X"); flipper_ir::field(s, "type: raw");
    flipper_ir::field(s, "frequency: 38000"); flipper_ir::field(s, line);
    CHECK(!flipper_ir::valid(s));
  }
  for (const char* line : {"frequency: 38001", "frequency: 19999", "frequency: 100001", "frequency: 4294967296"}) {
    flipper_ir::setName(s, "X"); flipper_ir::field(s, "type: raw");
    flipper_ir::field(s, line); flipper_ir::field(s, "data: 1");
    CHECK(!flipper_ir::valid(s));
  }
  std::string longData = "data:";
  for (size_t i = 0; i < flipper_ir::kMaxTimings; i++) longData += " 1";
  flipper_ir::setName(s, "bounded"); flipper_ir::field(s, "type: raw");
  flipper_ir::field(s, "frequency: 38000"); flipper_ir::field(s, longData.c_str());
  CHECK(flipper_ir::valid(s)); CHECK_EQ(s.count, 512);
  longData += " 1"; flipper_ir::setName(s, "too many");
  flipper_ir::field(s, "type: raw"); flipper_ir::field(s, "frequency: 38000");
  flipper_ir::field(s, longData.c_str()); CHECK(!flipper_ir::valid(s));
  flipper_ir::setName(s, "dup"); flipper_ir::field(s, "type: raw");
  flipper_ir::field(s, "frequency: 38000"); flipper_ir::field(s, "frequency: 38000");
  flipper_ir::field(s, "data: 1"); CHECK(!flipper_ir::valid(s));
}

static void testWpaHashWriter() {
  const uint8_t pmkid[16] = {
      0x00, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66, 0x77,
      0x88, 0x99, 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF};
  const uint8_t ap[6] = {0xAA, 0xBB, 0xCC, 0x01, 0x02, 0x03};
  const uint8_t sta[6] = {0x12, 0x34, 0x56, 0x78, 0x9A, 0xBC};
  const uint8_t zeroMac[6] = {0};
  const uint8_t essid[] = {'T', 'e', 's', 't'};
  const uint8_t maxEssid[WPA_ESSID_MAX] = {
      'A', 'B', 'C', 'D', 'E', 'F', 'G', 'H', 'I', 'J', 'K', 'L', 'M', 'N', 'O', 'P',
      'Q', 'R', 'S', 'T', 'U', 'V', 'W', 'X', 'Y', 'Z', '0', '1', '2', '3', '4', '5'};
  const uint8_t nonce[32] = {
      0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07,
      0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F,
      0x10, 0x11, 0x12, 0x13, 0x14, 0x15, 0x16, 0x17,
      0x18, 0x19, 0x1A, 0x1B, 0x1C, 0x1D, 0x1E, 0x1F};
  uint8_t eapol[WPA_EAPOL_MAX];
  for (size_t i = 0; i < sizeof(eapol); ++i) eapol[i] = (uint8_t)i;

  WpaLine line;
  // Valid PMKID line: 9 fields / 8 asterisks, uppercase hex.
  CHECK_EQ(wpaWritePmkid(&line, pmkid, ap, sta, essid, sizeof(essid)), WPA_OK);
  CHECK(!line.overflow);
  const char* expectPmkid =
      "WPA*01*00112233445566778899AABBCCDDEEFF*AABBCC010203*123456789ABC*54657374***";
  CHECK(std::strcmp(line.buf, expectPmkid) == 0);
  CHECK_EQ(line.len, std::strlen(expectPmkid));
  int stars = 0;
  for (size_t i = 0; i < line.len; ++i) if (line.buf[i] == '*') ++stars;
  CHECK_EQ(stars, 8);

  // PMKID validation errors.
  CHECK_EQ(wpaWritePmkid(nullptr, pmkid, ap, sta, essid, 4), WPA_ERR_ARGS);
  CHECK_EQ(wpaWritePmkid(&line, nullptr, ap, sta, essid, 4), WPA_ERR_ARGS);
  CHECK_EQ(wpaWritePmkid(&line, pmkid, zeroMac, sta, essid, 4), WPA_ERR_ARGS);
  CHECK_EQ(wpaWritePmkid(&line, pmkid, ap, zeroMac, essid, 4), WPA_ERR_ARGS);
  CHECK_EQ(wpaWritePmkid(&line, pmkid, nullptr, sta, essid, 4), WPA_ERR_ARGS);
  CHECK_EQ(wpaWritePmkid(&line, pmkid, ap, sta, nullptr, 4), WPA_ERR_ESSID);
  CHECK_EQ(wpaWritePmkid(&line, pmkid, ap, sta, essid, 0), WPA_ERR_ESSID);
  CHECK_EQ(wpaWritePmkid(&line, pmkid, ap, sta, maxEssid, WPA_ESSID_MAX + 1), WPA_ERR_ESSID);
  CHECK_EQ(wpaWritePmkid(&line, pmkid, ap, sta, essid, 1), WPA_OK);
  CHECK_EQ(wpaWritePmkid(&line, pmkid, ap, sta, maxEssid, WPA_ESSID_MAX), WPA_OK);

  // Valid EAPOL lines for all four hcxtools pair codes.
  const uint8_t shortEapol[4] = {0x01, 0x03, 0x00, 0x5F};
  CHECK_EQ(wpaWriteEapol(&line, pmkid, ap, sta, essid, sizeof(essid), nonce,
                         shortEapol, sizeof(shortEapol), WPA_PAIR_M1M2), WPA_OK);
  const char* expectEapol =
      "WPA*02*00112233445566778899AABBCCDDEEFF*AABBCC010203*123456789ABC*54657374*"
      "000102030405060708090A0B0C0D0E0F101112131415161718191A1B1C1D1E1F*"
      "0103005F*00";
  CHECK(std::strcmp(line.buf, expectEapol) == 0);
  CHECK_EQ(line.len, std::strlen(expectEapol));
  CHECK_EQ(wpaWriteEapol(&line, pmkid, ap, sta, essid, 4, nonce, shortEapol, 4, WPA_PAIR_M1M4), WPA_OK);
  CHECK(std::strcmp(line.buf + line.len - 3, "*02") == 0);
  CHECK_EQ(wpaWriteEapol(&line, pmkid, ap, sta, essid, 4, nonce, shortEapol, 4, WPA_PAIR_M2M3), WPA_OK);
  CHECK(std::strcmp(line.buf + line.len - 3, "*04") == 0);
  CHECK_EQ(wpaWriteEapol(&line, pmkid, ap, sta, essid, 4, nonce, shortEapol, 4, WPA_PAIR_M3M4), WPA_OK);
  CHECK(std::strcmp(line.buf + line.len - 3, "*06") == 0);

  // Worst-case valid EAPOL line (32-byte ESSID + 256-byte EAPOL) must fit without overflow.
  CHECK_EQ(wpaWriteEapol(&line, pmkid, ap, sta, maxEssid, WPA_ESSID_MAX, nonce,
                         eapol, WPA_EAPOL_MAX, WPA_PAIR_M2M3), WPA_OK);
  CHECK(!line.overflow);
  CHECK_EQ(line.len, 711u);
  stars = 0;
  for (size_t i = 0; i < line.len; ++i) if (line.buf[i] == '*') ++stars;
  CHECK_EQ(stars, 8);
  CHECK(std::strcmp(line.buf + line.len - 3, "*04") == 0);

  // EAPOL validation errors.
  CHECK_EQ(wpaWriteEapol(nullptr, pmkid, ap, sta, essid, 4, nonce, shortEapol, 4, 0), WPA_ERR_EAPOL);
  CHECK_EQ(wpaWriteEapol(&line, nullptr, ap, sta, essid, 4, nonce, shortEapol, 4, 0), WPA_ERR_EAPOL);
  CHECK_EQ(wpaWriteEapol(&line, pmkid, ap, sta, essid, 4, nullptr, shortEapol, 4, 0), WPA_ERR_EAPOL);
  CHECK_EQ(wpaWriteEapol(&line, pmkid, ap, sta, essid, 4, nonce, nullptr, 4, 0), WPA_ERR_EAPOL);
  CHECK_EQ(wpaWriteEapol(&line, pmkid, ap, sta, essid, 4, nonce, shortEapol, 3, 0), WPA_ERR_EAPOL);
  CHECK_EQ(wpaWriteEapol(&line, pmkid, ap, sta, essid, 4, nonce, eapol, WPA_EAPOL_MAX + 1, 0), WPA_ERR_EAPOL);
  CHECK_EQ(wpaWriteEapol(&line, pmkid, zeroMac, sta, essid, 4, nonce, shortEapol, 4, 0), WPA_ERR_ARGS);
  CHECK_EQ(wpaWriteEapol(&line, pmkid, ap, zeroMac, essid, 4, nonce, shortEapol, 4, 0), WPA_ERR_ARGS);
  CHECK_EQ(wpaWriteEapol(&line, pmkid, ap, sta, essid, 0, nonce, shortEapol, 4, 0), WPA_ERR_ESSID);

  // Overflow guard truncates safely, stays NUL-terminated, and clears on rewrite.
  wpaReset(&line);
  for (size_t i = 0; i < WPA_LINE_MAX + 20; ++i) wpaPut(&line, "A");
  CHECK(line.overflow);
  CHECK_EQ(line.len, (size_t)(WPA_LINE_MAX - 1));
  CHECK_EQ(line.buf[WPA_LINE_MAX - 1], '\0');
  CHECK_EQ(wpaWritePmkid(&line, pmkid, ap, sta, essid, 4), WPA_OK);
  CHECK(!line.overflow);
}

static void testKarmaAp() {
  KarmaTable k;
  karmaInit(nullptr);
  CHECK_EQ(karmaFind(nullptr, (const uint8_t*)"a", 1), -1);
  CHECK_EQ(karmaObserve(nullptr, (const uint8_t*)"a", 1), KARMA_IGNORE);
  CHECK_EQ(karmaOldest(nullptr), -1);
  karmaDrop(nullptr, 0);

  karmaInit(&k);
  CHECK_EQ(k.count, 0);
  CHECK_EQ(k.probeTotal, 0);
  CHECK_EQ(k.ignoredBroadcast, 0);
  CHECK_EQ(karmaOldest(&k), -1);

  // Broadcast / null / overlong probes are ignored.
  CHECK_EQ(karmaObserve(&k, (const uint8_t*)"", 0), KARMA_IGNORE);
  CHECK_EQ(karmaObserve(&k, nullptr, 0), KARMA_IGNORE);
  CHECK_EQ(karmaObserve(&k, nullptr, 4), KARMA_IGNORE);
  const uint8_t tooLong[KARMA_SSID_MAX + 1] = {0};
  CHECK_EQ(karmaObserve(&k, tooLong, sizeof(tooLong)), KARMA_IGNORE);
  CHECK_EQ(k.probeTotal, 4);
  CHECK_EQ(k.ignoredBroadcast, 2);
  CHECK_EQ(k.count, 0);

  // First sighting raises, repeat increments hits.
  const uint8_t home[] = {'H', 'o', 'm', 'e'};
  CHECK_EQ(karmaObserve(&k, home, sizeof(home)), KARMA_RAISE);
  CHECK_EQ(k.count, 1);
  int idx = karmaFind(&k, home, sizeof(home));
  CHECK_EQ(idx, 0);
  CHECK(std::strcmp(k.slot[idx].ssid, "Home") == 0);
  CHECK_EQ(k.slot[idx].hits, 1);
  CHECK_EQ(karmaObserve(&k, home, sizeof(home)), KARMA_KNOWN);
  CHECK_EQ(k.slot[idx].hits, 2);
  CHECK_EQ(k.count, 1);

  // Embedded NUL bytes compare by exact length.
  const uint8_t binA[4] = {'A', 0x00, 'B', '1'};
  const uint8_t binB[4] = {'A', 0x00, 'B', '2'};
  CHECK_EQ(karmaObserve(&k, binA, sizeof(binA)), KARMA_RAISE);
  CHECK_EQ(karmaObserve(&k, binB, sizeof(binB)), KARMA_RAISE);
  CHECK_EQ(karmaFind(&k, binA, sizeof(binA)), 1);
  CHECK_EQ(karmaFind(&k, binB, sizeof(binB)), 2);

  // Fill remaining slots; 17th distinct SSID returns KARMA_FULL.
  for (int i = 3; i < KARMA_MAX_APS; ++i) {
    char name[16];
    const int n = std::snprintf(name, sizeof(name), "AP%d", i);
    CHECK_EQ(karmaObserve(&k, (const uint8_t*)name, (size_t)n), KARMA_RAISE);
  }
  CHECK_EQ(k.count, KARMA_MAX_APS);
  const uint8_t extra[] = {'E', 'x', 't', 'r', 'a'};
  CHECK_EQ(karmaObserve(&k, extra, sizeof(extra)), KARMA_FULL);

  // Lowest-hit eviction picks slot 1 (hits == 1; slot 0 has hits == 2).
  CHECK_EQ(karmaOldest(&k), 1);

  // Dropping frees the slot and rejects bad indices cleanly.
  karmaDrop(&k, -1);
  karmaDrop(&k, KARMA_MAX_APS);
  karmaDrop(&k, 1);
  karmaDrop(&k, 1);
  CHECK_EQ(k.count, KARMA_MAX_APS - 1);
  CHECK_EQ(karmaObserve(&k, extra, sizeof(extra)), KARMA_RAISE);
  CHECK_EQ(k.count, KARMA_MAX_APS);
  CHECK_EQ(karmaFind(&k, extra, sizeof(extra)), 1);

  // Saturated hits (all 0xFFFF) must still select an eviction slot instead of -1.
  for (int i = 0; i < KARMA_MAX_APS; ++i) k.slot[i].hits = 0xFFFF;
  CHECK_EQ(karmaOldest(&k), 0);
  // Hit counter stays saturated at 0xFFFF on repeat observation.
  CHECK_EQ(karmaObserve(&k, extra, sizeof(extra)), KARMA_KNOWN);
  CHECK_EQ(k.slot[1].hits, 0xFFFF);
}

static void testHiddenAp() {
  HiddenEntry table[HIDDEN_MAX];
  uint8_t count = 99;
  const uint8_t bssidA[6] = {0xDE, 0xAD, 0xBE, 0xEF, 0x00, 0x01};
  const uint8_t bssidB[6] = {0xDE, 0xAD, 0xBE, 0xEF, 0x00, 0x02};
  const uint8_t name[] = {'C', 'l', 'o', 'a', 'k'};

  // Null pointer guards.
  hiddenInit(nullptr, &count);
  hiddenInit(table, nullptr);
  CHECK(!hiddenSameMac(nullptr, bssidA));
  CHECK(!hiddenSameMac(bssidA, nullptr));
  CHECK_EQ(hiddenFind(nullptr, bssidA), -1);
  CHECK_EQ(hiddenFind(table, nullptr), -1);
  CHECK_EQ(hiddenBeacon(nullptr, &count, bssidA, 0), HIDDEN_IGNORE);
  CHECK_EQ(hiddenBeacon(table, nullptr, bssidA, 0), HIDDEN_IGNORE);
  CHECK_EQ(hiddenBeacon(table, &count, nullptr, 0), HIDDEN_IGNORE);
  CHECK_EQ(hiddenReveal(nullptr, bssidA, name, sizeof(name)), HIDDEN_IGNORE);
  CHECK_EQ(hiddenReveal(table, nullptr, name, sizeof(name)), HIDDEN_IGNORE);

  hiddenInit(table, &count);
  CHECK_EQ(count, 0);

  // Non-empty beacon SSID is ignored.
  CHECK_EQ(hiddenBeacon(table, &count, bssidA, 5), HIDDEN_IGNORE);
  CHECK_EQ(count, 0);

  // First zero-length beacon records; second increments beacons.
  CHECK_EQ(hiddenBeacon(table, &count, bssidA, 0), HIDDEN_NEW);
  CHECK_EQ(count, 1);
  int idx = hiddenFind(table, bssidA);
  CHECK_EQ(idx, 0);
  CHECK(!table[idx].revealed);
  CHECK_EQ(table[idx].beacons, 1);
  CHECK_EQ(hiddenBeacon(table, &count, bssidA, 0), HIDDEN_KNOWN);
  CHECK_EQ(table[idx].beacons, 2);
  CHECK_EQ(count, 1);

  // Beacon saturation at 0xFFFF.
  table[idx].beacons = 0xFFFF;
  CHECK_EQ(hiddenBeacon(table, &count, bssidA, 0), HIDDEN_KNOWN);
  CHECK_EQ(table[idx].beacons, 0xFFFF);

  // Reveal validation and state transitions.
  CHECK_EQ(hiddenReveal(table, bssidB, name, sizeof(name)), HIDDEN_IGNORE);
  CHECK_EQ(hiddenReveal(table, bssidA, nullptr, 3), HIDDEN_IGNORE);
  CHECK_EQ(hiddenReveal(table, bssidA, name, 0), HIDDEN_IGNORE);
  const uint8_t overlong[HIDDEN_SSID_MAX + 1] = {0};
  CHECK_EQ(hiddenReveal(table, bssidA, overlong, sizeof(overlong)), HIDDEN_IGNORE);
  CHECK_EQ(hiddenReveal(table, bssidA, name, sizeof(name)), HIDDEN_REVEALED);
  CHECK(table[idx].revealed);
  CHECK_EQ(table[idx].len, sizeof(name));
  CHECK(std::strcmp(table[idx].ssid, "Cloak") == 0);
  const uint8_t other[] = {'O', 't', 'h', 'e', 'r'};
  CHECK_EQ(hiddenReveal(table, bssidA, other, sizeof(other)), HIDDEN_KNOWN);
  CHECK(std::strcmp(table[idx].ssid, "Cloak") == 0);

  // Full table rejects new BSSIDs; max-length SSID and embedded NUL copy cleanly.
  uint8_t mac[6] = {0xAA, 0xBB, 0xCC, 0x00, 0x00, 0x00};
  for (int i = 1; i < HIDDEN_MAX; ++i) {
    mac[5] = (uint8_t)i;
    CHECK_EQ(hiddenBeacon(table, &count, mac, 0), HIDDEN_NEW);
  }
  CHECK_EQ(count, HIDDEN_MAX);
  mac[5] = 0xFE;
  CHECK_EQ(hiddenBeacon(table, &count, mac, 0), HIDDEN_FULL);
  CHECK_EQ(count, HIDDEN_MAX);

  mac[5] = 1;
  uint8_t maxName[HIDDEN_SSID_MAX];
  for (size_t i = 0; i < HIDDEN_SSID_MAX; ++i) maxName[i] = (uint8_t)('a' + (i % 26));
  maxName[3] = 0x00;
  CHECK_EQ(hiddenReveal(table, mac, maxName, HIDDEN_SSID_MAX), HIDDEN_REVEALED);
  const int mIdx = hiddenFind(table, mac);
  CHECK_EQ(table[mIdx].len, HIDDEN_SSID_MAX);
  CHECK(std::memcmp(table[mIdx].ssid, maxName, HIDDEN_SSID_MAX) == 0);
  CHECK_EQ(table[mIdx].ssid[HIDDEN_SSID_MAX], '\0');
}

static void testProbeFlood() {
  PfState s;
  uint8_t buf[PF_FRAME_MAX];

  // Null pointer guards.
  CHECK_EQ(pfRand(nullptr), 0u);
  uint32_t seed = 0;
  pfRandomMac(nullptr, s.mac);
  pfRandomMac(&seed, nullptr);
  pfInit(nullptr);
  CHECK(!pfSetSsid(nullptr, "x", 1));
  CHECK(!pfSetInterval(nullptr, PF_DEFAULT_MS));
  CHECK(!pfDue(nullptr, 0));
  pfMarkSent(nullptr, 0);
  pfMarkFailed(nullptr);
  CHECK_EQ(pfBuildFrame(nullptr, buf, sizeof(buf)), 0u);
  CHECK_EQ(pfBuildFrame(&s, nullptr, sizeof(buf)), 0u);

  // Init defaults.
  pfInit(&s);
  CHECK_EQ(s.sent, 0u);
  CHECK_EQ(s.failed, 0u);
  CHECK_EQ(s.intervalMs, PF_DEFAULT_MS);
  CHECK(!s.running);
  CHECK_EQ(s.mode, PF_WILDCARD);
  CHECK_EQ(s.ssidLen, 0u);

  // Deterministic PRNG (including zero seed) and LAA unicast MAC bits.
  uint32_t s1 = 0, s2 = 0;
  uint8_t m1[6], m2[6];
  pfRandomMac(&s1, m1);
  pfRandomMac(&s2, m2);
  CHECK(std::memcmp(m1, m2, 6) == 0);
  CHECK_EQ(m1[0] & 0x03, 0x02);
  std::memcpy(s.mac, m1, 6);

  // SSID and interval validation.
  CHECK(!pfSetSsid(&s, nullptr, 0));
  const char tooLong[PF_SSID_MAX + 2] = "012345678901234567890123456789012";
  CHECK(!pfSetSsid(&s, tooLong, PF_SSID_MAX + 1));
  CHECK(pfSetSsid(&s, "LabNet", 6));
  CHECK_EQ(s.mode, PF_DIRECTED);
  CHECK_EQ(s.ssidLen, 6u);
  CHECK(std::strcmp(s.ssid, "LabNet") == 0);

  CHECK(!pfSetInterval(&s, PF_MIN_MS - 1));
  CHECK(pfSetInterval(&s, 20));
  CHECK_EQ(s.intervalMs, 20u);

  // Pacing and 32-bit millis() wraparound.
  CHECK(!pfDue(&s, 100));
  s.running = true;
  CHECK(pfDue(&s, 100));
  pfMarkSent(&s, 0xFFFFFFFCu);
  CHECK_EQ(s.sent, 1u);
  CHECK(!pfDue(&s, 0xFFFFFFFCu + 19u));
  CHECK(pfDue(&s, 0x00000010u));  // 20 ms elapsed across wrap
  pfMarkFailed(&s);
  CHECK_EQ(s.failed, 1u);
  s.sent = 0xFFFFFFFFu;
  s.failed = 0xFFFFFFFFu;
  pfMarkSent(&s, 10);
  pfMarkFailed(&s);
  CHECK_EQ(s.sent, 0xFFFFFFFFu);
  CHECK_EQ(s.failed, 0xFFFFFFFFu);

  // Directed probe request: verify IEEE 802.11 management header offsets.
  const size_t n = pfBuildFrame(&s, buf, sizeof(buf));
  CHECK_EQ(n, 24u + 2u + 6u + 4u);
  CHECK_EQ(buf[0], 0x40); CHECK_EQ(buf[1], 0x00);      // frame control: probe req
  CHECK_EQ(buf[2], 0x00); CHECK_EQ(buf[3], 0x00);      // duration
  for (int i = 0; i < 6; ++i) CHECK_EQ(buf[4 + i], 0xFF);    // addr1: DA
  CHECK(std::memcmp(buf + 10, s.mac, 6) == 0);               // addr2: SA
  for (int i = 0; i < 6; ++i) CHECK_EQ(buf[16 + i], 0xFF);   // addr3: BSSID
  CHECK_EQ(buf[22], 0x00); CHECK_EQ(buf[23], 0x00);    // seq/frag
  CHECK_EQ(buf[24], 0x00); CHECK_EQ(buf[25], 6u);      // SSID IE
  CHECK(std::memcmp(buf + 26, "LabNet", 6) == 0);
  CHECK_EQ(buf[32], 0x01); CHECK_EQ(buf[33], 0x02);
  CHECK_EQ(buf[34], 0x82); CHECK_EQ(buf[35], 0x84);

  // Small buffer handling: too small -> 0, exact without rates -> need.
  CHECK_EQ(pfBuildFrame(&s, buf, 31), 0u);
  CHECK_EQ(pfBuildFrame(&s, buf, 32), 32u);

  // Wildcard probe and corrupted ssidLen guard.
  CHECK(pfSetSsid(&s, "", 0));
  CHECK_EQ(s.mode, PF_WILDCARD);
  CHECK_EQ(pfBuildFrame(&s, buf, sizeof(buf)), 30u);
  CHECK_EQ(buf[24], 0x00); CHECK_EQ(buf[25], 0x00);
  CHECK_EQ(buf[26], 0x01); CHECK_EQ(buf[27], 0x02);
  s.ssidLen = PF_SSID_MAX + 1;
  CHECK_EQ(pfBuildFrame(&s, buf, sizeof(buf)), 0u);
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
  testPmkidExtraction();
  testStationTracker();
  testFlipperIr();
  testIrTiming();
  testWpaHashWriter();
  testKarmaAp();
  testHiddenAp();
  testProbeFlood();

  std::printf("%d checks, %d failure(s)\n", g_checks, g_failures);
  return g_failures == 0 ? 0 : 1;
}
