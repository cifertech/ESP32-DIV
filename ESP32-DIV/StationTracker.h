#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

// Passive association observations, not proof of current association.
namespace station_tracker {
struct Event {
  uint8_t station[6], bssid[6];
  bool response, accepted, reassociation;
};
inline bool validUnicast(const uint8_t* p) {
  if (p[0] & 1) return false;
  uint8_t v = 0; for (int i = 0; i < 6; ++i) v |= p[i];
  return v != 0;
}
// Management subtype classification adapted from NRSuite (MIT). See
// docs/third-party/nrsuite for source and copyright. No guessed data-frame
// associations: association responses may have been missed or spoofed.
inline bool parse(const uint8_t* frame, size_t len, Event& out) {
  if (!frame || len < 24) return false;
  const uint8_t f = frame[0];
  if ((f & 0x0f) != 0 || (frame[1] & 0x47) || (frame[22] & 0x0f)) return false;
  const uint8_t subtype = f >> 4;
  if (subtype > 3) return false;
  const bool response = (subtype & 1) != 0;
  const bool reassoc = (subtype & 2) != 0;
  if (len < (response ? 30u : (reassoc ? 34u : 28u))) return false;
  const uint8_t* sta = response ? frame + 4 : frame + 10;
  const uint8_t* ap = response ? frame + 10 : frame + 4;
  if (!validUnicast(sta) || !validUnicast(ap) || !memcmp(sta, ap, 6) ||
      memcmp(ap, frame + 16, 6)) return false;
  memcpy(out.station, sta, 6); memcpy(out.bssid, ap, 6);
  out.response = response;
  out.reassociation = reassoc;
  out.accepted = response && frame[26] == 0 && frame[27] == 0;
  return true;
}
class Table {
 public:
  static constexpr size_t capacity = 12;
  struct Entry {
    uint8_t station[6], bssid[6], channel;
    uint16_t requests, accepted, rejected;
    uint32_t lastSeenMs;
    bool used;
  };
  void reset() { memset(entries_, 0, sizeof(entries_)); next_ = 0; }
  void observe(const Event& event, uint8_t channel, uint32_t now) {
    size_t slot = capacity;
    for (size_t i = 0; i < capacity; ++i) {
      if (entries_[i].used && !memcmp(entries_[i].station, event.station, 6) &&
          !memcmp(entries_[i].bssid, event.bssid, 6)) { slot = i; break; }
    }
    if (slot == capacity) {
      slot = next_; next_ = (next_ + 1) % capacity;
      memset(&entries_[slot], 0, sizeof(entries_[slot]));
      memcpy(entries_[slot].station, event.station, 6);
      memcpy(entries_[slot].bssid, event.bssid, 6);
      entries_[slot].used = true;
    }
    Entry& entry = entries_[slot];
    uint16_t& counter = !event.response ? entry.requests : event.accepted ? entry.accepted : entry.rejected;
    if (counter != UINT16_MAX) ++counter;
    entry.channel = channel; entry.lastSeenMs = now;
  }
  const Entry* at(size_t i) const { return i < capacity && entries_[i].used ? &entries_[i] : nullptr; }
 private:
  Entry entries_[capacity]{};
  size_t next_ = 0;
};
} // namespace station_tracker
