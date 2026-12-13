/* WPA 4-way handshake (EAPOL-Key) identification from captured 802.11 frames.
 *
 * Why this exists: Packet Monitor already writes a radiotap PCAP of whatever
 * the radio hears, and that file is the deliverable for any capture challenge.
 * But a monitor-mode capture at a venue is mostly beacons, probe requests and
 * ARP; the few frames that matter are the four EAPOL-Key messages of a WPA
 * handshake, and out of thousands of packets they are invisible on a screen.
 * Without this, a "did I get it?" answer requires pulling the SD card and
 * running Wireshark -- which is fine after the fact and useless during.
 *
 * What a handshake actually is, because the numbering is the part people get
 * wrong: WPA2-PSK proves the passphrase with four EAPOL-Key frames exchanged
 * between the supplicant (station) and authenticator (AP). Frames 1 and 3 come
 * from the AP, 2 and 4 from the station. Offline cracking needs the ANonce
 * (frame 1), the SNonce and MIC (frame 2), and the MIC from frame 3 -- so a
 * *pair* of frames 1+2, or 2+3, is enough. Capturing "two frames" is therefore
 * not a weaker result than four, and this reports which messages were seen
 * rather than pretending only a full four is a success.
 *
 * The Key Information field is what distinguishes them (802.11i-2004 8.5.2).
 * Bit positions, which are easy to get wrong because several published tables
 * label them from the wrong end -- 0x0008 is Key *Type* (pairwise), not Ack:
 *   bits 0-2 (0x0007) Key Descriptor Version
 *   bit 3    (0x0008) Key Type          1 = pairwise, the handshake case
 *   bits 4-5 (0x0030) Key Index         group keys only
 *   bit 6    (0x0040) Install
 *   bit 7    (0x0080) Key Ack
 *   bit 8    (0x0100) Key MIC
 *   bit 9    (0x0200) Secure
 *   bit 12   (0x1000) Encrypted Key Data
 * Frame number from those bits, using the real values an AP sends
 * (0x008A, 0x010A, 0x13CA, 0x030A):
 *   1: Ack, no MIC                          (0x008A)
 *   2: MIC, no Ack, no Install, not Secure  (0x010A)
 *   3: Ack + MIC + Install                  (0x13CA)
 *   4: MIC, no Ack, no Install, Secure      (0x030A)
 * M2 and M4 differ only in the Secure bit; without it every M4 reports as M2.
 * Anything else is not a handshake frame and is rejected rather than guessed.
 *
 * Deliberately *not* done here: no decryption, no PMKID extraction from RSN IE
 * (that needs peeking in a beacon's vendor IE and is a separate feature), no
 * storage of the passphrase or MIC. This only classifies frames and keeps
 * counts, which is what a status screen needs.
 *
 * Kept free of Arduino/ESP-IDF types so the frame parsing can be host-tested
 * against real captured bytes. See tests/test_main.cpp.
 */
#ifndef EAPOL_H
#define EAPOL_H

#include <stddef.h>
#include <stdint.h>

namespace eapol {

/* True when an 802.11 frame control field looks like a data frame.
 *
 * Needed by callers that have the frame control but not a parsed frame, e.g.
 * to decide whether a hardware promiscuous filter should admit data traffic at
 * all. Checking type bits here rather than in each caller keeps the "2 ==
 * data" constant in one place. */
bool isDataFrameControl(uint16_t frameControl);

/* LLC/SNAP header that marks an EAPOL payload inside a data frame:
 *   AA AA 03 00 00 00 88 8E
 * The last two bytes are the EtherType. Written as bytes rather than a u64
 * because frame data is only guaranteed byte-aligned. */
constexpr size_t kSnapLen = 8;
constexpr uint8_t kSnap[kSnapLen] = {0xAA, 0xAA, 0x03, 0x00, 0x00, 0x00, 0x88, 0x8E};

/* 802.11 data frame header, without QoS/address4.
 *
 *  0-1  frame control   2-3  duration
 *  4-9  addr1 (RA)     10-15 addr2 (TA)   16-21 addr3 (BSSID)
 * 22-23 sequence control
 * 24..  LLC/SNAP then EAPOL
 *
 * A QoS data frame inserts 2 bytes after the sequence control, which moves the
 * payload to 26. Getting this wrong is the usual reason an EAPOL scan finds
 * nothing: APs commonly send handshake frames as QoS data. */
constexpr size_t kDataHeaderLen = 24;
constexpr size_t kQosHeaderLen = 26;

/* One EAPOL-Key frame, reduced to the fields worth reporting. */
struct KeyFrame {
  uint8_t message;      /* 1..4 as derived from Key Information bits */
  uint8_t descriptor;   /* key descriptor version, bits 0-2 */
  uint16_t keyInfo;     /* raw Key Information, for display/debug */
  uint8_t replayCounter[8];
  /* Station and AP MACs, taken from the 802.11 header. Which of addr1/addr2 is
   * which depends on direction: management-style, the transmitter is the
   * authenticator on 1 and 3, the supplicant on 2 and 4. */
  uint8_t transmitter[6];
  uint8_t receiver[6];
  /* addr3, which for a handshake frame is the BSSID on both directions. This
   * is the key to group frames by network: transmitter alone would split one
   * network into an AP entry and a station entry, and there would be nothing
   * to correlate. */
  uint8_t bssid[6];
};

/* True if a byte string starts with the EAPOL LLC/SNAP header. */
bool startsWithSnap(const uint8_t* data, size_t len);

/* Length of the 802.11 header for a data frame with this frame-control field.
 *
 * Returns 0 when the frame is not data (type bits != 2), because every
 * subtype of management and control either has no EAPOL or a different header
 * layout. Also returns 0 for data subtypes that carry no payload. */
size_t dataHeaderLength(uint16_t frameControl);

/* Parses an 802.11 data frame and, if it is an EAPOL-Key message of the
 * 4-way handshake, fills `out` and returns true.
 *
 * Returns false for: non-data frames, fragmented/truncated frames, non-EAPOL
 * payloads, EAPOL types other than Key (EAP-Packet/EAPOL-Start), key
 * descriptor versions this does not recognise, and Key Information
 * combinations that are not one of the four handshake messages.
 *
 * `len` is the captured length, which may be shorter than the frame really is,
 * so every read is bounds-checked.
 *
 * `out` is only written on success, so a caller can retry into the same struct
 * without clearing it between frames.
 */
bool parseKeyFrame(const uint8_t* data, size_t len, KeyFrame& out);

/* Human-readable message number for a screen, e.g. "M2". Returns "?" for
 * anything outside 1..4 so a bad parse is visible rather than blank. */
const char* messageLabel(uint8_t message);

/* Tracks which of the four messages have been seen for one BSSID.
 *
 * Separate from parsing so the state machine can be tested without frames.
 * The bitmask is the point: a screen wants "M1 M2 -- M3" or a count, and
 * counting frames instead of messages reports 4 when an AP retransmitted M1
 * three times and nothing else arrived.
 */
class Tracker {
 public:
  void reset();
  /* Records a frame. Returns true if this message had not been seen before for
   * this BSSID, so the caller can tell "new" from "retransmission". */
  bool observe(const KeyFrame& frame);

  void setBssid(const uint8_t* bssid);
  bool hasBssid() const { return hasBssid_; }

  /* True once the messages needed for an offline crack are present.
   *
   * Which pair: frame 1 carries ANonce, frame 2 carries SNonce + MIC, frame 3
   * carries a MIC over data the station can verify. 1+2 is a complete
   * HMAC handshake; 2+3 works because the MIC in 3 proves the same PTK.
   * So either pair is enough and a lone 1 or lone 2 is not. */
  bool crackable() const;

  bool seen(uint8_t message) const;
  uint8_t mask() const { return mask_; }
  /* Count of distinct handshake messages seen, 0..4. */
  uint8_t distinctCount() const;

 private:
  uint8_t mask_ = 0;
  uint8_t bssid_[6] = {0};
  bool hasBssid_ = false;
};

/* Bit for one message, so callers do not hardcode 1<<2. */
constexpr uint8_t bitFor(uint8_t message) {
  return (message >= 1 && message <= 4) ? (uint8_t)(1u << (message - 1)) : 0;
}

constexpr uint8_t kNeedForCrack = 0x03; /* messages 1 and 2 */

/* Tracks handshakes for several networks at once.
 *
 * One Tracker is not enough in practice. A room has multiple APs, every
 * station that associates produces its own handshake, and the interesting
 * question is "which network did I actually get?" -- so frames are grouped by
 * BSSID.
 *
 * Fixed capacity, no allocation: this runs inside the promiscuous callback,
 * which must not block or fragment the heap. When the table is full the
 * oldest entry is reused, so a long capture keeps the most recent networks
 * rather than silently ignoring everything after the eighth.
 */
class Table {
 public:
  static constexpr size_t kCapacity = 12;

  struct Entry {
    uint8_t bssid[6];
    uint8_t mask;
    uint16_t frames;  /* frames observed, retransmissions included */
    bool used;
  };

  void reset();

  /* Records a frame, creating an entry if needed. Returns the entry index, or
   * -1 if the frame is invalid. Never allocates. */
  int observe(const KeyFrame& frame);

  /* Index of the entry for a BSSID, or -1. */
  int find(const uint8_t* bssid) const;

  const Entry* at(size_t index) const;
  size_t size() const { return kCapacity; }

  /* Number of entries currently holding a BSSID. */
  size_t count() const;

  /* Index of the first entry that is crackable, or -1. Order is insertion
   * order, so the earliest capture wins, which is what a "show me what I got"
   * screen should display. */
  int firstCrackable() const;

 private:
  Entry entries_[kCapacity];
  size_t next_ = 0; /* round-robin victim when full */
};

}  // namespace eapol

#endif  // EAPOL_H
