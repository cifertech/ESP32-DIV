#pragma once

#include <stdint.h>

namespace TST507 {

// Hardware-independent decoder for the 16-byte Manchester-I frame used by
// TST-507 TPMS sensors. Derived from cterwilliger/tst_tpms (MIT); see the
// accompanying third_party/TST-507-TPMS/LICENSE.
//
// This function parses an already captured 16-byte CC1101 packet. It does
// not configure or operate the radio.
struct Reading {
  uint32_t sensorId;
  uint16_t pressureRaw;
  float pressurePsi;
  int16_t temperatureC;
};

inline bool decodeRawFrame(const uint8_t raw[16], Reading& out) {
  static const uint8_t manchesterNibble[16] = {
      0xAA, 0xA9, 0xA6, 0xA5, 0x9A, 0x99, 0x96, 0x95,
      0x6A, 0x69, 0x66, 0x65, 0x5A, 0x59, 0x56, 0x55
  };

  uint8_t shifted[16] = {};
  uint8_t decoded[8] = {};

  // Restore the two sync bits removed by the CC1101 packet engine.
  for (uint8_t i = 0; i < 16; ++i) {
    const uint8_t previous = (i == 0) ? 0x01 : raw[i - 1];
    shifted[i] = static_cast<uint8_t>((raw[i] >> 2) |
                                      (previous << 6));
  }

  // Convert each Manchester byte pair to one decoded byte. Reject invalid
  // symbols rather than silently converting them to zero.
  for (uint8_t i = 0; i < 8; ++i) {
    int8_t high = -1;
    int8_t low = -1;
    for (uint8_t j = 0; j < 16; ++j) {
      if (shifted[i * 2] == manchesterNibble[j]) high = static_cast<int8_t>(j);
      if (shifted[i * 2 + 1] == manchesterNibble[j]) low = static_cast<int8_t>(j);
    }
    if (high < 0 || low < 0) return false;
    decoded[i] = static_cast<uint8_t>((high << 4) | low);
  }

  uint8_t sum = 0;
  for (uint8_t i = 1; i < 8; ++i) sum = static_cast<uint8_t>(sum + decoded[i]);
  if (sum != decoded[0]) return false;

  out.sensorId = (static_cast<uint32_t>(decoded[1]) << 16) |
                 (static_cast<uint32_t>(decoded[2]) << 8) |
                 decoded[3];
  out.pressureRaw = static_cast<uint16_t>(
      ((decoded[7] & 0x0F) << 8) | decoded[4]);

  // Upstream formula: raw / 0.4 gives kPa; convert kPa to psi.
  out.pressurePsi = (static_cast<float>(out.pressureRaw) / 0.4f) / 6.895f;
  out.temperatureC = static_cast<int16_t>(decoded[5]) - 50;
  return true;
}

}  // namespace TST507
