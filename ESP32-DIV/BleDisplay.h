#pragma once
// BleDisplay.h — pure, host-testable helpers for rendering binary BLE
// advertisement data on the small display. No Arduino dependencies so the
// host test suite (tests/test_ble_display.cpp) can compile this directly.

#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Render up to `maxBytes` of binary data as an uppercase hex string with
// single-space separators, e.g. "DE AD BE EF". Appends " ..." when the data
// is longer than maxBytes. Binary data is never treated as a C string, so
// embedded NUL bytes cannot truncate the output.
static inline void bleDataHexPrefix(const uint8_t* data, size_t len,
                                    size_t maxBytes, char* out, size_t outCap) {
  if (!out || outCap == 0) {
    return;
  }
  out[0] = '\0';
  if (!data || len == 0) {
    return;
  }
  static const char kHex[] = "0123456789ABCDEF";
  const size_t n = len < maxBytes ? len : maxBytes;
  size_t pos = 0;
  for (size_t i = 0; i < n; i++) {
    // Each byte needs 2 chars plus a separator (except after the last one).
    const size_t need = 2 + (i + 1 < n ? 1 : 0);
    if (pos + need >= outCap) {
      break;
    }
    const uint8_t b = data[i];
    out[pos++] = kHex[b >> 4];
    out[pos++] = kHex[b & 0x0F];
    if (i + 1 < n) {
      out[pos++] = ' ';
    }
  }
  if (len > n) {
    static const char kSuffix[] = " ...";
    const size_t slen = sizeof(kSuffix) - 1;
    if (pos + slen < outCap) {
      memcpy(out + pos, kSuffix, slen);
      pos += slen;
    }
  }
  out[pos] = '\0';
}
