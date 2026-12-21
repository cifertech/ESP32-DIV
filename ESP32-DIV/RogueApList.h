#pragma once
#include <stdint.h>
#include <string.h>

namespace rogue_ap {
static constexpr uint8_t kCapacity = 24;
struct Allowlist {
  uint8_t macs[kCapacity][6]{};
  uint8_t count = 0;
  bool contains(const uint8_t* mac) const {
    if (!mac) return false;
    for (uint8_t i=0; i<count; ++i) if (memcmp(macs[i], mac, 6)==0) return true;
    return false;
  }
  bool toggle(const uint8_t* mac) {
    if (!mac) return false;
    for (uint8_t i=0; i<count; ++i) {
      if (memcmp(macs[i], mac, 6)==0) {
        for (uint8_t j=i+1; j<count; ++j) memcpy(macs[j-1], macs[j], 6);
        --count; return true;
      }
    }
    if (count >= kCapacity) return false;
    memcpy(macs[count++], mac, 6); return true;
  }
  bool load(const uint8_t* bytes, size_t length) {
    count=0;
    if ((!bytes && length) || length % 6 || length > sizeof(macs)) return false;
    if (length) memcpy(macs, bytes, length);
    count=static_cast<uint8_t>(length/6);
    for (uint8_t i=0; i<count; ++i)
      for (uint8_t j=0; j<i; ++j)
        if (memcmp(macs[i], macs[j], 6)==0) { count=0; return false; }
    return true;
  }
};
}
