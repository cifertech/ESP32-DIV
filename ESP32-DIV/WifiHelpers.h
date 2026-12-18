#pragma once
// WifiHelpers.h — pure, host-testable helpers for Wi-Fi list bounds,
// management-frame length checks, and counter saturation. No Arduino
// dependencies so the host test suite (tests/test_wifi_helpers.cpp) can
// compile this file directly.

#include <stdint.h>

// Clamp a scan result count to the board's configured AP list capacity.
// Returns the first `capacity` results; callers must not assume these are
// the strongest signals.
static inline int clampApCount(int n, int capacity) {
  if (n < 0) return 0;
  if (capacity < 0) return 0;
  return n > capacity ? capacity : n;
}

// Minimum 802.11 management frame length needed to safely read the frame
// control byte (offset 0) and the transmitter address (offset 10, 6 bytes):
// 2 (frame control) + 2 (duration) + 6 (addr1) + 6 (addr2) = 16 bytes.
static constexpr uint16_t kDeauthFrameMinLen = 16;

// True when a received management frame is long enough to inspect for a
// deauthentication frame (frame control 0xC0) and read its sender address.
static inline bool deauthFrameInspectable(uint16_t frameLen) {
  return frameLen >= kDeauthFrameMinLen;
}

// Saturating increment for detector counters: never wraps past INT_MAX.
static inline void saturatingIncrement(int& counter) {
  if (counter < 2147483647) {
    counter++;
  }
}

// Clamp a raw EEPROM credential count into the valid range. A count read
// from EEPROM can be garbage (e.g. erased flash reads 0xFF); normalizing
// here keeps every reader inside the credential area.
static inline int clampCredCount(int rawCount, int maxCreds) {
  if (rawCount < 0) return 0;
  if (rawCount > maxCreds) return maxCreds;
  return rawCount;
}
