#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include "src/opendroneid/opendroneid.h"

// Receive-only ASD-STAN/ASTM message-pack beacons. This does not cover BLE,
// Wi-Fi NAN, 5 GHz, or DJI proprietary formats. Values are unauthenticated.
namespace remote_id {
struct Capture {
  uint8_t transmitter[6];
  ODID_MessagePack_encoded pack;
};
inline bool parseBeacon(const uint8_t* frame, size_t len, Capture& out) {
  // 24 byte 802.11 management header and 12 byte beacon fixed fields.
  if (!frame || len < 36 || (frame[0] & 0xff) != 0x80 || (frame[1] & 0x03)) return false;
  size_t pos = 36;
  while (pos + 2 <= len) {
    const uint8_t id = frame[pos], n = frame[pos + 1];
    pos += 2;
    if (n > len - pos) return false;
    const uint8_t* ie = frame + pos;
    // Vendor OUI FA:0B:BC, subtype 0D, message counter, then pack.
    if (id == 221 && n >= 8 && ie[0] == 0xfa && ie[1] == 0x0b &&
        ie[2] == 0xbc && ie[3] == 0x0d) {
      const uint8_t* pack = ie + 5;
      size_t packLen = n - 5;
      if ((pack[0] >> 4) != 0x0f || pack[1] != ODID_MESSAGE_SIZE ||
          pack[2] == 0 || pack[2] > ODID_PACK_MAX_MESSAGES) return false;
      const size_t required = 3 + (size_t)pack[2] * ODID_MESSAGE_SIZE;
      if (required > packLen) return false;
      memset(&out, 0, sizeof(out));
      memcpy(out.transmitter, frame + 10, 6);
      memcpy(&out.pack, pack, required);
      return true;
    }
    pos += n;
  }
  return false;
}
} // namespace remote_id
