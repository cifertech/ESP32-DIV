#include "Eapol.h"

#include <string.h>

namespace eapol {
namespace {

/* EAPOL fields use network byte order; 802.11 frame control is little-endian. */
inline uint16_t be16(const uint8_t* p) {
  return (uint16_t)((uint16_t)p[0] << 8 | p[1]);
}

inline bool isDataFrame(uint16_t fc) {
  /* Frame control: bits 2-3 are the type. 2 == data. */
  return ((fc >> 2) & 0x3) == 2;
}

}  // namespace

bool isDataFrameControl(uint16_t frameControl) {
  return isDataFrame(frameControl);
}

bool startsWithSnap(const uint8_t* data, size_t len) {
  if (!data || len < kSnapLen) return false;
  return memcmp(data, kSnap, kSnapLen) == 0;
}

size_t dataHeaderLength(uint16_t frameControl) {
  if (!isDataFrame(frameControl)) return 0;

  /* Subtype (bits 4-7). Only subtypes that carry a payload are useful:
   * 0 data, 4 null (no payload), 8 QoS data, 12 QoS null.
   * Null frames have no body at all, so treating them as header-only avoids
   * reading past the end looking for a SNAP header that cannot be there. */
  const uint8_t subtype = (uint8_t)((frameControl >> 4) & 0xF);
  const bool qos = (subtype & 0x8) != 0;
  const bool nullFrame = (subtype & 0x4) != 0;
  if (nullFrame) return 0;

  return qos ? kQosHeaderLen : kDataHeaderLen;
}

bool parseKeyFrame(const uint8_t* data, size_t len, KeyFrame& out) {
  if (!data) return false;
  /* Smallest possible: data header + SNAP + EAPOL-Key body (95 bytes). The
   * shortest real handshake frame is 99 bytes with a 24-byte header. Checking
   * a floor up front keeps every later offset in range without repeated
   * per-field guards. */
  if (len < kDataHeaderLen + kSnapLen) return false;

  const uint16_t fc = (uint16_t)(data[0] | ((uint16_t)data[1] << 8));
  const size_t hdrLen = dataHeaderLength(fc);
  if (hdrLen == 0) return false;

  /* A "more fragments" or "retry" bit does not change offsets, but a
   * fragmented payload cannot be parsed as a whole EAPOL frame. */
  const bool moreFragments = (fc & 0x0400) != 0;
  if (moreFragments || (data[22] & 0x0f) != 0 || (fc & 0x4000)) return false;
  // Four-address WDS frames have no BSSID in the usual address fields.
  if ((fc & 0x0300) == 0x0300) return false;

  if (len < hdrLen + kSnapLen) return false;
  const uint8_t* payload = data + hdrLen;
  if (!startsWithSnap(payload, len - hdrLen)) return false;

  const uint8_t* eapolFrame = payload + kSnapLen;
  size_t remaining = len - hdrLen - kSnapLen;

  /* EAPOL header: version(1) type(1) length(2) then the body.
   * type 3 == EAPOL-Key, which is the only one carrying handshake data. */
  if (remaining < 4) return false;
  const uint8_t version = eapolFrame[0];
  const uint8_t type = eapolFrame[1];
  const uint16_t bodyLen = be16(eapolFrame + 2);
  if (type != 3) return false;

  // A truncated capture may still have enough bytes to classify the flags.
  // But a declared body smaller than those flags is not an EAPOL-Key frame.
  if (bodyLen < 3) return false;

  /* EAPOL-Key body layout:
   *   0     descriptor type
   *   1-2   key information
   *   3-4   key length
   *   5-12  replay counter
   *   13-28 nonce
   *   29-44 IV
   *   45-52 RSC
   *   53-64 ID
   *   65-80 MIC
   *   81-82 key data length
   * So the Key Information field needs 3 bytes of body. */
  const size_t available = remaining - 4;
  if (available < 3) return false;

  const uint8_t descriptorType = eapolFrame[4];
  /* Descriptor type 2 is RSN (WPA2). Type 1 is WPA (TKIP). Type 254 is
   * WPA2-PSK-CCMP in some vendor frames. Anything else is not a WPA
   * handshake and would produce a nonsense message number. */
  if (descriptorType != 1 && descriptorType != 2 && descriptorType != 254) return false;

  const uint16_t keyInfo = be16(eapolFrame + 5);
  const uint8_t keyVersion = (uint8_t)(keyInfo & 0x7);
  if (keyVersion > 3) return false; /* 0 = use group key, 4-7 undefined */

  /* Bit positions matter: 0x0008 is Key Type (pairwise), 0x0080 is Ack and
   * 0x0100 is MIC. Treating 0x0008 as Ack -- the easy mistake, because 0x8 is
   * the Ack bit in the 802.11 *frame control* -- marked every frame as M1,
   * since all four handshake messages have the pairwise Key Type set. */
  const bool pairwise = (keyInfo & 0x0008) != 0;
  const bool install = (keyInfo & 0x0040) != 0;
  const bool ack = (keyInfo & 0x0080) != 0;
  const bool mic = (keyInfo & 0x0100) != 0;
  const bool secure = (keyInfo & 0x0200) != 0;

  /* A group-key handshake uses the same EtherType and would otherwise be
   * reported as a 4-way exchange. Key Type 0 is the group case. */
  if (!pairwise) return false;

  /* Map the flags to a message number. These four rows are the whole of the
   * 4-way handshake detection; every other combination is rejected rather
   * than assigned a best guess. */
  uint8_t message = 0;
  if (ack && !mic) {
    message = 1;
  } else if (ack && mic && install) {
    message = 3;
  } else if (!ack && mic && !install) {
    /* M2 and M4 have identical Ack/MIC/Install flags. The Secure bit is what
     * separates them: an M4 acknowledges the group key, so Secure is set. */
    message = secure ? 4 : 2;
  } else {
    return false;
  }

  (void)version; /* EAPOL protocol version 1 or 2; not needed for classification */

  out.message = message;
  out.descriptor = keyVersion;
  out.keyInfo = keyInfo;
  /* Replay counter sits at body offset 5. It only needs 8 bytes of body,
   * which the 3-byte Key Information check above does not guarantee, so this
   * is guarded separately. Reporting a zeroed counter is correct for a
   * truncated capture; matching frames by it is left to the caller. */
  if (available >= 13) {
    memcpy(out.replayCounter, eapolFrame + 9, 8);
  } else {
    memset(out.replayCounter, 0, 8);
  }
  memcpy(out.transmitter, data + 10, 6);
  memcpy(out.receiver, data + 4, 6);
  const uint8_t* bssid = (fc & 0x0100) ? data + 4 :
                         (fc & 0x0200) ? data + 10 : data + 16;
  memcpy(out.bssid, bssid, 6);
  return true;
}

bool extractPmkid(const uint8_t* data, size_t len, Pmkid& out) {
  KeyFrame frame{};
  if (!parseKeyFrame(data, len, frame) || frame.message != 1) return false;
  // Only an AP-to-station M1, not a broadcast/group or WDS frame.
  if (memcmp(frame.transmitter, frame.bssid, 6) || (frame.receiver[0] & 1)) return false;
  const uint16_t fc = (uint16_t)(data[0] | ((uint16_t)data[1] << 8));
  const size_t hdr = dataHeaderLength(fc);
  const size_t prefix = hdr + kSnapLen;
  if (len - prefix < 99) return false;
  const uint8_t* eapol = data + prefix;
  if (eapol[4] != 2) return false; // RSN key descriptor
  const size_t bodyLen = be16(eapol + 2);
  const size_t keyLen = be16(eapol + 97);
  if (bodyLen < 95 || keyLen != bodyLen - 95 || keyLen > len - prefix - 99) return false;
  const uint8_t* fields = eapol + 99;
  // Adapted from GotchiFlip WifiScanner::findPmkid (MIT); see
  // docs/third-party/gotchiflip for the copyright notice and license.
  size_t i = 0;
  const uint8_t oui[] = {0x00, 0x0f, 0xac};
  while (i + 2 <= keyLen) {
    const uint8_t id = fields[i], elen = fields[i + 1];
    if ((size_t)elen > keyLen - i - 2) return false;
    if (id == 0xdd && elen >= 20 && !memcmp(fields + i + 2, oui, 3) && fields[i + 5] == 4) {
      bool nonzero = false;
      for (size_t j = 0; j < 16; ++j) nonzero |= fields[i + 6 + j] != 0;
      if (!nonzero) return false;
      memcpy(out.value, fields + i + 6, 16);
      memcpy(out.bssid, frame.bssid, 6);
      memcpy(out.station, frame.receiver, 6);
      return true;
    }
    i += 2 + elen;
  }
  return false;
}

const char* messageLabel(uint8_t message) {
  switch (message) {
    case 1: return "M1";
    case 2: return "M2";
    case 3: return "M3";
    case 4: return "M4";
    default: return "?";
  }
}

void Tracker::reset() {
  mask_ = 0;
  memset(bssid_, 0, sizeof(bssid_));
  hasBssid_ = false;
}

void Tracker::setBssid(const uint8_t* bssid) {
  if (!bssid) return;
  memcpy(bssid_, bssid, 6);
  hasBssid_ = true;
}

bool Tracker::observe(const KeyFrame& frame) {
  const uint8_t bit = bitFor(frame.message);
  if (bit == 0) return false;
  const bool isNew = (mask_ & bit) == 0;
  mask_ |= bit;
  return isNew;
}

bool Tracker::seen(uint8_t message) const {
  const uint8_t bit = bitFor(message);
  return bit != 0 && (mask_ & bit) != 0;
}

uint8_t Tracker::distinctCount() const {
  uint8_t n = 0;
  for (uint8_t i = 0; i < 4; i++) {
    if (mask_ & (1u << i)) n++;
  }
  return n;
}

bool Tracker::crackable() const {
  /* 1+2 is the canonical pair. 2+3 also yields a crackable hash because both
   * carry a MIC under the same PTK, and it is common to miss frame 1 when
   * joining a handshake already in progress. */
  const bool has1and2 = seen(1) && seen(2);
  const bool has2and3 = seen(2) && seen(3);
  return has1and2 || has2and3;
}

// ── Table ──────────────────────────────────────────────────────────────

void Table::reset() {
  memset(entries_, 0, sizeof(entries_));
  next_ = 0;
}

int Table::find(const uint8_t* bssid) const {
  if (!bssid) return -1;
  for (size_t i = 0; i < kCapacity; i++) {
    if (entries_[i].used && memcmp(entries_[i].bssid, bssid, 6) == 0) {
      return (int)i;
    }
  }
  return -1;
}

int Table::observe(const KeyFrame& frame) {
  const uint8_t bit = bitFor(frame.message);
  if (bit == 0) return -1;

  int idx = find(frame.bssid);
  if (idx < 0) {
    /* Prefer a free slot; fall back to round-robin so a capture longer than
     * kCapacity networks keeps working instead of going blind. */
    for (size_t i = 0; i < kCapacity; i++) {
      if (!entries_[i].used) {
        idx = (int)i;
        break;
      }
    }
    if (idx < 0) {
      idx = (int)next_;
      next_ = (next_ + 1) % kCapacity;
    }
    memset(&entries_[idx], 0, sizeof(entries_[idx]));
    memcpy(entries_[idx].bssid, frame.bssid, 6);
    entries_[idx].used = true;
  }

  entries_[idx].mask |= bit;
  /* Saturating: a flood of retransmissions must not wrap to zero and make a
   * busy network look idle. */
  if (entries_[idx].frames < 0xFFFF) entries_[idx].frames++;
  return idx;
}

const Table::Entry* Table::at(size_t index) const {
  if (index >= kCapacity || !entries_[index].used) return nullptr;
  return &entries_[index];
}

size_t Table::count() const {
  size_t n = 0;
  for (size_t i = 0; i < kCapacity; i++) {
    if (entries_[i].used) n++;
  }
  return n;
}

int Table::firstCrackable() const {
  /* Insertion order is not slot order once the table wraps, but early slots
   * staying occupied is the common case and the ordering guarantee is only
   * "a crackable one, preferring low index". Callers that care about recency
   * read the frames counter instead. */
  for (size_t i = 0; i < kCapacity; i++) {
    if (!entries_[i].used) continue;
    const uint8_t m = entries_[i].mask;
    const bool has2 = (m & 0x02) != 0;
    if (has2 && ((m & 0x01) != 0 || (m & 0x04) != 0)) return (int)i;
  }
  return -1;
}

}  // namespace eapol
