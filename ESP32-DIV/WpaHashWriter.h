// hashcat mode 22000 line writer. Pure logic, host-testable.
// Format: https://hashcat.net/wiki/doku.php?id=cracking_wpawpa2
// 01 = PMKID, 02 = EAPOL pair. MACs unseparated uppercase, ESSID hex.
#ifndef WPA_HASH_WRITER_H
#define WPA_HASH_WRITER_H

#include <stdint.h>
#include <stddef.h>

// Worst-case WPA*02* line:
//   "WPA*02*"(7) + mic(32) + "*"(1) + ap(12) + "*"(1) + sta(12) + "*"(1)
//   + essid(64) + "*"(1) + nonce(64) + "*"(1) + eapol(512) + "*"(1)
//   + pair(2) + NUL(1) = 712 bytes. (512 would truncate EAPOL frames > 156 B.)
#define WPA_LINE_MAX   768
#define WPA_ESSID_MAX  32
#define WPA_EAPOL_MAX  256

// Lower bits are the message pair; hcxtools values.
enum WpaPair {
  WPA_PAIR_M1M2 = 0x00,
  WPA_PAIR_M1M4 = 0x02,
  WPA_PAIR_M2M3 = 0x04,
  WPA_PAIR_M3M4 = 0x06
};

enum WpaStatus {
  WPA_OK = 0,
  WPA_ERR_ARGS,
  WPA_ERR_ESSID,
  WPA_ERR_ROOM,
  WPA_ERR_EAPOL
};

struct WpaLine {
  char   buf[WPA_LINE_MAX];
  size_t len;
  bool   overflow;
};

static inline void wpaReset(WpaLine *l) {
  l->len = 0;
  l->overflow = false;
  l->buf[0] = 0;
}

static inline void wpaPut(WpaLine *l, const char *s) {
  if (l->overflow) return;
  while (*s) {
    if (l->len + 1 >= WPA_LINE_MAX) { l->overflow = true; l->buf[l->len] = 0; return; }
    l->buf[l->len++] = *s++;
  }
  l->buf[l->len] = 0;
}

static inline void wpaHexByte(WpaLine *l, uint8_t v) {
  static const char H[] = "0123456789ABCDEF";
  char t[3] = { H[v >> 4], H[v & 0x0F], 0 };
  wpaPut(l, t);
}

static inline void wpaHexMac(WpaLine *l, const uint8_t *mac) {
  for (int i = 0; i < 6; i++) wpaHexByte(l, mac[i]);
}

static inline void wpaHexBuf(WpaLine *l, const uint8_t *d, size_t n) {
  for (size_t i = 0; i < n; i++) wpaHexByte(l, d[i]);
}

static inline void wpaPairCode(WpaLine *l, uint8_t p) {
  static const char H[] = "0123456789ABCDEF";
  char t[3] = { H[(p >> 4) & 0x0F], H[p & 0x0F], 0 };
  wpaPut(l, t);
}

static inline bool wpaMacValid(const uint8_t *m) {
  if (!m) return false;
  for (int i = 0; i < 6; i++) if (m[i]) return true;
  return false;
}

static inline bool wpaEssidValid(const uint8_t *e, size_t n) {
  return e && n >= 1 && n <= WPA_ESSID_MAX;
}

// PMKID form. pmkid is 16 bytes.
static inline WpaStatus wpaWritePmkid(WpaLine *l, const uint8_t *pmkid,
                                     const uint8_t *ap, const uint8_t *sta,
                                     const uint8_t *essid, size_t essidLen) {
  if (!l || !pmkid || !wpaMacValid(ap) || !wpaMacValid(sta)) return WPA_ERR_ARGS;
  if (!wpaEssidValid(essid, essidLen)) return WPA_ERR_ESSID;

  wpaReset(l);
  wpaPut(l, "WPA*01*");
  wpaHexBuf(l, pmkid, 16);
  wpaPut(l, "*");
  wpaHexMac(l, ap);
  wpaPut(l, "*");
  wpaHexMac(l, sta);
  wpaPut(l, "*");
  wpaHexBuf(l, essid, essidLen);
  wpaPut(l, "***");
  return l->overflow ? WPA_ERR_ROOM : WPA_OK;
}

// EAPOL form. mic is 16 bytes, nonce is 32 bytes, eapol is the raw frame.
static inline WpaStatus wpaWriteEapol(WpaLine *l, const uint8_t *mic,
                                      const uint8_t *ap, const uint8_t *sta,
                                      const uint8_t *essid, size_t essidLen,
                                      const uint8_t *nonce,
                                      const uint8_t *eapol, size_t eapolLen,
                                      uint8_t pair) {
  if (!l || !mic || !nonce || !eapol || eapolLen < 4 || eapolLen > WPA_EAPOL_MAX)
    return WPA_ERR_EAPOL;
  if (!wpaMacValid(ap) || !wpaMacValid(sta)) return WPA_ERR_ARGS;
  if (!wpaEssidValid(essid, essidLen)) return WPA_ERR_ESSID;

  wpaReset(l);
  wpaPut(l, "WPA*02*");
  wpaHexBuf(l, mic, 16);
  wpaPut(l, "*");
  wpaHexMac(l, ap);
  wpaPut(l, "*");
  wpaHexMac(l, sta);
  wpaPut(l, "*");
  wpaHexBuf(l, essid, essidLen);
  wpaPut(l, "*");
  wpaHexBuf(l, nonce, 32);
  wpaPut(l, "*");
  wpaHexBuf(l, eapol, eapolLen);
  wpaPut(l, "*");
  wpaPairCode(l, pair);
  return l->overflow ? WPA_ERR_ROOM : WPA_OK;
}

#endif  // WPA_HASH_WRITER_H
