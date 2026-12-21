#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Bounded snapshot helpers for scan results. Duplicate SSIDs are only hints;
// legitimate multi-AP networks and BSSID spoofing produce identical observations.
namespace wifi_survey {
static constexpr size_t kMaxAps = 64;
struct Ap { char ssid[33]; uint8_t bssid[6]; int8_t rssi; uint8_t channel; };
struct Snapshot {
  Ap aps[kMaxAps]{};
  uint16_t channels[14]{};
  size_t count = 0;
  size_t total = 0;
  void add(const char* ssid, const uint8_t* bssid, int rssi, int channel) {
    ++total;
    if (channel >= 1 && channel <= 14 && channels[channel-1] != UINT16_MAX) ++channels[channel-1];
    if (count == kMaxAps || !bssid) return;
    Ap& ap = aps[count++];
    size_t len = 0;
    if (ssid) while (len < 32 && ssid[len]) { ap.ssid[len] = ssid[len]; ++len; }
    ap.ssid[len] = '\0';
    memcpy(ap.bssid, bssid, 6);
    ap.rssi = rssi < -127 ? -127 : rssi > 0 ? 0 : static_cast<int8_t>(rssi);
    ap.channel = channel >= 1 && channel <= 14 ? static_cast<uint8_t>(channel) : 0;
  }
  bool duplicate(size_t i) const {
    if (i >= count || !aps[i].ssid[0]) return false;
    for (size_t j = 0; j < count; ++j) {
      if (i != j && strcmp(aps[i].ssid, aps[j].ssid) == 0 &&
          memcmp(aps[i].bssid, aps[j].bssid, 6) != 0) return true;
    }
    return false;
  }
  size_t duplicateCount() const {
    size_t n = 0; for (size_t i = 0; i < count; ++i) if (duplicate(i)) ++n;
    return n;
  }
  size_t duplicateAt(size_t index) const {
    for (size_t i = 0; i < count; ++i) if (duplicate(i) && index-- == 0) return i;
    return count;
  }
};
}
