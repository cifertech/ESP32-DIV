// Probe request flood. Pacing + frame construction only; the radio call
// lives in wifi.cpp. Randomised source MAC defeats AP-side probe caching.
#ifndef PROBE_FLOOD_H
#define PROBE_FLOOD_H

#include <stdint.h>
#include <stddef.h>

#define PF_SSID_MAX      32
#define PF_FRAME_MAX     128
#define PF_DEFAULT_MS    10      // ~100 frames/s, well inside airtime budget
#define PF_MIN_MS        2

enum PfMode {
  PF_DIRECTED = 0,   // named SSID, elicits a probe response
  PF_WILDCARD        // zero-length SSID, broadcast probe
};

struct PfState {
  uint32_t sent;
  uint32_t failed;
  uint32_t lastMs;
  uint16_t intervalMs;
  uint8_t  mac[6];
  bool     running;
  PfMode   mode;
  uint8_t  ssidLen;
  char     ssid[PF_SSID_MAX + 1];
};

// xorshift32, so the host test is deterministic.
static inline uint32_t pfRand(uint32_t *s) {
  if (!s) return 0;
  uint32_t x = *s ? *s : 0x9E3779B9u;
  x ^= x << 13; x ^= x >> 17; x ^= x << 5;
  *s = x;
  return x;
}

// Locally-administered unicast MAC.
static inline void pfRandomMac(uint32_t *seed, uint8_t *mac) {
  if (!seed || !mac) return;
  for (int i = 0; i < 6; i++) mac[i] = (uint8_t)(pfRand(seed) >> 24);
  mac[0] = (uint8_t)((mac[0] & 0xFC) | 0x02);
}

static inline void pfInit(PfState *s) {
  if (!s) return;
  s->sent = 0; s->failed = 0; s->lastMs = 0;
  s->intervalMs = PF_DEFAULT_MS;
  s->running = false;
  s->mode = PF_WILDCARD;
  s->ssidLen = 0;
  s->ssid[0] = 0;
  for (int i = 0; i < 6; i++) s->mac[i] = 0;
}

static inline bool pfSetSsid(PfState *s, const char *ssid, size_t len) {
  if (!s || !ssid || len > PF_SSID_MAX) return false;
  for (size_t i = 0; i < len; i++) s->ssid[i] = ssid[i];
  s->ssid[len] = 0;
  s->ssidLen = (uint8_t)len;
  s->mode = len ? PF_DIRECTED : PF_WILDCARD;
  return true;
}

static inline bool pfSetInterval(PfState *s, uint16_t ms) {
  if (!s || ms < PF_MIN_MS) return false;
  s->intervalMs = ms;
  return true;
}

// True when the pacing budget allows another frame.
static inline bool pfDue(const PfState *s, uint32_t nowMs) {
  if (!s || !s->running) return false;
  if (s->sent == 0) return true;
  return (uint32_t)(nowMs - s->lastMs) >= s->intervalMs;
}

static inline void pfMarkSent(PfState *s, uint32_t nowMs) {
  if (!s) return;
  s->lastMs = nowMs;
  if (s->sent < 0xFFFFFFFFu) s->sent++;
}

static inline void pfMarkFailed(PfState *s) {
  if (!s) return;
  if (s->failed < 0xFFFFFFFFu) s->failed++;
}

// 24-byte IEEE 802.11 management header + SSID element (+ optional supported
// rates). Returns bytes written, 0 on error. Does not include the FCS.
static inline size_t pfBuildFrame(const PfState *s, uint8_t *out, size_t cap) {
  if (!s || !out || s->ssidLen > PF_SSID_MAX) return 0;
  size_t need = 24 + 2 + s->ssidLen;
  if (cap < need) return 0;

  out[0] = 0x40; out[1] = 0x00;                        // frame control: probe req
  out[2] = 0x00; out[3] = 0x00;                        // duration
  for (int i = 0; i < 6; i++) out[4 + i] = 0xFF;       // addr1: DA broadcast
  for (int i = 0; i < 6; i++) out[10 + i] = s->mac[i]; // addr2: SA
  for (int i = 0; i < 6; i++) out[16 + i] = 0xFF;      // addr3: BSSID broadcast
  out[22] = 0x00; out[23] = 0x00;                      // seq/frag
  out[24] = 0x00;                                      // SSID element id
  out[25] = s->ssidLen;
  for (size_t i = 0; i < s->ssidLen; i++) out[26 + i] = (uint8_t)s->ssid[i];

  // Rate set element (1 and 2 Mbps basic), required for some APs to answer.
  if (cap < need + 4) return need;
  out[need] = 0x01; out[need + 1] = 0x02; out[need + 2] = 0x82; out[need + 3] = 0x84;
  return need + 4;
}

#endif  // PROBE_FLOOD_H
