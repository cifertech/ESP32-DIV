// Hidden-AP detection: a beacon with a zero-length SSID marks a cloaked
// network; the name only appears in probe responses or association frames.
// Pure table logic.
#ifndef HIDDEN_AP_H
#define HIDDEN_AP_H

#include <stdint.h>
#include <stddef.h>

#define HIDDEN_MAX      16
#define HIDDEN_SSID_MAX 32

struct HiddenEntry {
  uint8_t  bssid[6];
  char     ssid[HIDDEN_SSID_MAX + 1];
  uint8_t  len;
  uint16_t beacons;
  bool     used;
  bool     revealed;
};

enum HiddenResult {
  HIDDEN_NEW = 0,   // first sighting, record and report
  HIDDEN_KNOWN,     // already tracked (or already revealed)
  HIDDEN_REVEALED,  // name just arrived
  HIDDEN_FULL,
  HIDDEN_IGNORE
};

static inline void hiddenInit(HiddenEntry *t, uint8_t *count) {
  if (!t || !count) return;
  for (int i = 0; i < HIDDEN_MAX; i++) {
    t[i].used = false; t[i].revealed = false; t[i].len = 0;
    t[i].beacons = 0; t[i].ssid[0] = 0;
    for (int j = 0; j < 6; j++) t[i].bssid[j] = 0;
  }
  *count = 0;
}

static inline bool hiddenSameMac(const uint8_t *a, const uint8_t *b) {
  if (!a || !b) return false;
  for (int i = 0; i < 6; i++) if (a[i] != b[i]) return false;
  return true;
}

static inline int hiddenFind(const HiddenEntry *t, const uint8_t *bssid) {
  if (!t || !bssid) return -1;
  for (int i = 0; i < HIDDEN_MAX; i++)
    if (t[i].used && hiddenSameMac(t[i].bssid, bssid)) return i;
  return -1;
}

// Beacon with empty SSID.
static inline HiddenResult hiddenBeacon(HiddenEntry *t, uint8_t *count,
                                        const uint8_t *bssid, size_t ssidLen) {
  if (!t || !count || !bssid || ssidLen != 0) return HIDDEN_IGNORE;

  int at = hiddenFind(t, bssid);
  if (at >= 0) {
    if (t[at].beacons < 0xFFFF) t[at].beacons++;
    return HIDDEN_KNOWN;
  }

  for (int i = 0; i < HIDDEN_MAX; i++) {
    if (t[i].used) continue;
    for (int j = 0; j < 6; j++) t[i].bssid[j] = bssid[j];
    t[i].used = true;
    t[i].revealed = false;
    t[i].beacons = 1;
    t[i].len = 0;
    t[i].ssid[0] = 0;
    (*count)++;
    return HIDDEN_NEW;
  }
  return HIDDEN_FULL;
}

// Name arrives from a probe response or association.
static inline HiddenResult hiddenReveal(HiddenEntry *t, const uint8_t *bssid,
                                        const uint8_t *ssid, size_t ssidLen) {
  if (!t || !bssid || !ssid || ssidLen == 0 || ssidLen > HIDDEN_SSID_MAX) return HIDDEN_IGNORE;

  int at = hiddenFind(t, bssid);
  if (at < 0) return HIDDEN_IGNORE;
  if (t[at].revealed) return HIDDEN_KNOWN;

  for (size_t j = 0; j < ssidLen; j++) t[at].ssid[j] = (char)ssid[j];
  t[at].ssid[ssidLen] = 0;
  t[at].len = (uint8_t)ssidLen;
  t[at].revealed = true;
  return HIDDEN_REVEALED;
}

#endif  // HIDDEN_AP_H
