#include <cassert>
#include <cstdint>
#include "../ESP32-DIV/TST507Decoder.h"

static const uint8_t kManchester[16] = {
    0xAA, 0xA9, 0xA6, 0xA5, 0x9A, 0x99, 0x96, 0x95,
    0x6A, 0x69, 0x66, 0x65, 0x5A, 0x59, 0x56, 0x55
};

static void makeRawFrame(const uint8_t decoded[8], uint8_t raw[16]) {
  uint8_t shifted[16] = {};
  for (uint8_t i = 0; i < 8; ++i) {
    shifted[i * 2] = kManchester[(decoded[i] >> 4) & 0x0F];
    shifted[i * 2 + 1] = kManchester[decoded[i] & 0x0F];
  }
  // Invert the two-bit reconstruction performed by decodeRawFrame.
  for (uint8_t i = 0; i < 16; ++i) {
    const uint8_t nextHigh = (i == 15) ? 0 : static_cast<uint8_t>(shifted[i + 1] >> 6);
    raw[i] = static_cast<uint8_t>((shifted[i] << 2) | nextHigh);
  }
}

int main() {
  uint8_t decoded[8] = {0, 0x56, 0x3E, 0xD9, 0x2C, 75, 0x00, 0x01};
  for (uint8_t i = 1; i < 8; ++i) decoded[0] = static_cast<uint8_t>(decoded[0] + decoded[i]);

  uint8_t raw[16] = {};
  makeRawFrame(decoded, raw);

  TST507::Reading reading = {};
  assert(TST507::decodeRawFrame(raw, reading));
  assert(reading.sensorId == 0x563ED9u);
  assert(reading.pressureRaw == 0x012Cu);
  assert(reading.temperatureC == 25);
  assert(reading.pressurePsi > 108.0f && reading.pressurePsi < 110.0f);

  decoded[0] ^= 0x01;  // Corrupt the checksum.
  makeRawFrame(decoded, raw);
  assert(!TST507::decodeRawFrame(raw, reading));
  return 0;
}
