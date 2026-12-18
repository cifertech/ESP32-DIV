#pragma once
#include <stddef.h>
#include <stdint.h>

// Privacy-preserving parser for 802.11 management observations. It returns
// aggregate event flags only: caller code must not retain BSSID, source MAC,
// or SSID bytes.
namespace wifi_ghost {

enum class Kind : uint8_t { None, Beacon, ProbeResponse, ProbeRequest };

struct Observation {
  Kind kind = Kind::None;
  bool hiddenSsid = false;
};

inline bool parse(const uint8_t* frame, size_t len, Observation& out) {
  out = Observation{};
  if (!frame || len < 24) return false;
  const uint8_t fc0 = frame[0];
  if ((fc0 & 0x03u) != 0 || (fc0 & 0x0cu) != 0 || (frame[1] & 0x03u) != 0) return false;
  const uint8_t subtype = fc0 & 0xf0u;
  if (subtype == 0x40u) {
    out.kind = Kind::ProbeRequest;
    return true;
  }
  if (subtype != 0x80u && subtype != 0x50u) return false;
  if (len < 36) return false; // 24-byte header plus fixed beacon fields

  bool ssidSeen = false;
  bool hidden = false;
  size_t pos = 36;
  while (pos + 2 <= len) {
    const uint8_t id = frame[pos++];
    const uint8_t ieLen = frame[pos++];
    if (ieLen > len - pos) return false;
    if (id == 0) {
      ssidSeen = true;
      hidden = ieLen == 0 || frame[pos] == 0;
    }
    pos += ieLen;
  }
  if (pos != len) return false;
  out.kind = subtype == 0x80u ? Kind::Beacon : Kind::ProbeResponse;
  out.hiddenSsid = ssidSeen && hidden;
  return true;
}

struct Totals {
  uint32_t beaconFrames = 0;
  uint32_t hiddenBeaconFrames = 0;
  uint32_t probeResponses = 0;
  uint32_t probeRequests = 0;
};

inline void observe(Totals& totals, const Observation& event) {
  uint32_t* counter = nullptr;
  switch (event.kind) {
    case Kind::Beacon:
      counter = &totals.beaconFrames;
      if (event.hiddenSsid && totals.hiddenBeaconFrames != UINT32_MAX) ++totals.hiddenBeaconFrames;
      break;
    case Kind::ProbeResponse: counter = &totals.probeResponses; break;
    case Kind::ProbeRequest: counter = &totals.probeRequests; break;
    default: return;
  }
  if (*counter != UINT32_MAX) ++*counter;
}

}  // namespace wifi_ghost
