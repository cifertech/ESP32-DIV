// Karma: answer any non-broadcast probe request with an AP of that name.
// Pure table logic. The radio side only needs "which SSID to raise next".
#ifndef KARMA_AP_H
#define KARMA_AP_H

#include <stdint.h>
#include <stddef.h>

#define KARMA_MAX_APS  16
#define KARMA_SSID_MAX 32

struct KarmaEntry {
  char     ssid[KARMA_SSID_MAX + 1];
  uint8_t  len;
  uint16_t hits;
  bool     used;
};

struct KarmaTable {
  KarmaEntry slot[KARMA_MAX_APS];
  uint8_t    count;
  uint16_t   probeTotal;
  uint16_t   ignoredBroadcast;
};

enum KarmaAction {
  KARMA_RAISE = 0,   // new SSID, caller should create the AP
  KARMA_KNOWN,       // already served, just count it
  KARMA_IGNORE,      // wildcard, empty, null, or overlong
  KARMA_FULL
};

static inline void karmaInit(KarmaTable *k) {
  if (!k) return;
  for (int i = 0; i < KARMA_MAX_APS; i++) {
    k->slot[i].used = false;
    k->slot[i].len = 0;
    k->slot[i].hits = 0;
    k->slot[i].ssid[0] = 0;
  }
  k->count = 0;
  k->probeTotal = 0;
  k->ignoredBroadcast = 0;
}

// Zero-length SSID in a probe request is the wildcard probe.
static inline bool karmaIsBroadcast(const uint8_t *ssid, size_t len) {
  (void)ssid;
  return len == 0;
}

static inline bool karmaSame(const KarmaEntry *e, const uint8_t *ssid, size_t len) {
  if (!e || (!ssid && len > 0) || e->len != len) return false;
  for (size_t i = 0; i < len; i++)
    if ((uint8_t)e->ssid[i] != ssid[i]) return false;
  return true;
}

static inline int karmaFind(const KarmaTable *k, const uint8_t *ssid, size_t len) {
  if (!k) return -1;
  for (int i = 0; i < KARMA_MAX_APS; i++)
    if (k->slot[i].used && karmaSame(&k->slot[i], ssid, len)) return i;
  return -1;
}

static inline KarmaAction karmaObserve(KarmaTable *k, const uint8_t *ssid, size_t len) {
  if (!k) return KARMA_IGNORE;
  k->probeTotal++;

  if (karmaIsBroadcast(ssid, len)) { k->ignoredBroadcast++; return KARMA_IGNORE; }
  if (!ssid || len > KARMA_SSID_MAX) return KARMA_IGNORE;

  int at = karmaFind(k, ssid, len);
  if (at >= 0) {
    if (k->slot[at].hits < 0xFFFF) k->slot[at].hits++;
    return KARMA_KNOWN;
  }

  for (int i = 0; i < KARMA_MAX_APS; i++) {
    if (k->slot[i].used) continue;
    for (size_t j = 0; j < len; j++) k->slot[i].ssid[j] = (char)ssid[j];
    k->slot[i].ssid[len] = 0;
    k->slot[i].len = (uint8_t)len;
    k->slot[i].hits = 1;
    k->slot[i].used = true;
    k->count++;
    return KARMA_RAISE;
  }
  return KARMA_FULL;
}

// Lowest-hit eviction for a full table (ties break by lowest slot index):
// caller tears down the AP first.
static inline int karmaOldest(const KarmaTable *k) {
  if (!k) return -1;
  int best = -1;
  uint16_t least = 0xFFFF;
  for (int i = 0; i < KARMA_MAX_APS; i++) {
    if (!k->slot[i].used) continue;
    if (best < 0 || k->slot[i].hits < least) { least = k->slot[i].hits; best = i; }
  }
  return best;
}

static inline void karmaDrop(KarmaTable *k, int idx) {
  if (!k || idx < 0 || idx >= KARMA_MAX_APS || !k->slot[idx].used) return;
  k->slot[idx].used = false;
  k->slot[idx].len = 0;
  k->slot[idx].hits = 0;
  k->slot[idx].ssid[0] = 0;
  if (k->count) k->count--;
}

#endif  // KARMA_AP_H
