#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

namespace ibeacon {
constexpr size_t kManufacturerLength = 25;
struct Data { uint8_t manufacturer[kManufacturerLength]; };
// Manufacturer data includes Apple's little-endian company ID, followed by
// the iBeacon 02 15 type/length and 16-byte UUID, major, minor and TX power.
inline bool parse(const uint8_t* bytes, size_t len, Data& out) {
  if (!bytes || len != kManufacturerLength || bytes[0] != 0x4c ||
      bytes[1] != 0x00 || bytes[2] != 0x02 || bytes[3] != 0x15) return false;
  memcpy(out.manufacturer, bytes, kManufacturerLength);
  return true;
}
inline uint16_t major(const Data& d) { return (uint16_t)((d.manufacturer[20] << 8) | d.manufacturer[21]); }
inline uint16_t minor(const Data& d) { return (uint16_t)((d.manufacturer[22] << 8) | d.manufacturer[23]); }
} // namespace ibeacon
