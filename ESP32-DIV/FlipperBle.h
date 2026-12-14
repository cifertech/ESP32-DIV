#pragma once
// 16-bit advertised-service signatures adapted from Ghost ESP (MIT).
// See docs/third-party/ghost-esp; UUIDs are spoofable and not unique identity.
#include <stddef.h>
#include <stdint.h>
namespace flipper_ble {
static constexpr uint16_t kServices[] = {0x3081, 0x3082, 0x3083};
inline bool matches(uint16_t uuid) {
  for (uint16_t candidate : kServices) if (uuid == candidate) return true;
  return false;
}
// Parse legacy BLE AD structures. Ignore malformed and incomplete fields.
inline bool hasSignature(const uint8_t* data, size_t size) {
  if (!data) return false;
  size_t pos = 0;
  while (pos < size) {
    const size_t length = data[pos++];
    if (!length) break;
    if (length > size - pos) return false;
    const uint8_t type = data[pos];
    if (type == 0x02 || type == 0x03) {
      const size_t end = pos + length;
      for (size_t i = pos + 1; i + 1 < end; i += 2) {
        if (matches(static_cast<uint16_t>(data[i] | (uint16_t(data[i+1]) << 8)))) return true;
      }
    }
    pos += length;
  }
  return false;
}
} // namespace flipper_ble
