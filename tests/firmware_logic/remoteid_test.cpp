#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include "RemoteId.h"

int main() {
  ODID_BasicID_data id;
  odid_initBasicIDData(&id);
  id.IDType = ODID_IDTYPE_SERIAL_NUMBER;
  strcpy(id.UASID, "TEST123");
  ODID_MessagePack_data pack;
  odid_initMessagePackData(&pack);
  pack.MsgPackSize = 2;
  assert(encodeBasicIDMessage(&pack.Messages[0].basicId, &id) == ODID_SUCCESS);
  ODID_Location_data location;
  odid_initLocationData(&location);
  location.Latitude = 47.1234567;
  location.Longitude = -122.1234567;
  assert(encodeLocationMessage(&pack.Messages[1].location, &location) == ODID_SUCCESS);
  ODID_MessagePack_encoded encoded{};
  assert(encodeMessagePack(&encoded, &pack) == ODID_SUCCESS);

  uint8_t frame[256]{};
  frame[0] = 0x80;
  frame[10] = 0xA1;
  frame[36] = 221;
  const size_t packLen = 3 + 2 * ODID_MESSAGE_SIZE;
  frame[37] = 5 + packLen;
  frame[38] = 0xfa; frame[39] = 0x0b; frame[40] = 0xbc; frame[41] = 0x0d;
  frame[42] = 1;
  memcpy(frame + 43, &encoded, packLen);
  const size_t len = 43 + packLen;
  remote_id::Capture captured{};
  assert(remote_id::parseBeacon(frame, len, captured));
  assert(captured.transmitter[0] == 0xa1);
  ODID_UAS_Data decoded;
  odid_initUasData(&decoded);
  assert(decodeMessagePack(&decoded, &captured.pack) == ODID_SUCCESS);
  assert(decoded.BasicIDValid[0] && !strcmp(decoded.BasicID[0].UASID, "TEST123"));
  assert(decoded.LocationValid && fabs(decoded.Location.Latitude - location.Latitude) < 0.000001);
  for (size_t i = 0; i < len; ++i) assert(!remote_id::parseBeacon(frame, i, captured));
  frame[0]=0x40; assert(!remote_id::parseBeacon(frame, len, captured)); frame[0]=0x80;
  frame[38]=0; assert(!remote_id::parseBeacon(frame, len, captured)); frame[38]=0xfa;
  frame[44]=24; assert(!remote_id::parseBeacon(frame, len, captured)); frame[44]=25;
  frame[45]=10; assert(!remote_id::parseBeacon(frame, len, captured)); frame[45]=2;
  frame[45]=0; assert(!remote_id::parseBeacon(frame, len, captured));
  assert(!remote_id::parseBeacon(nullptr, len, captured));
  puts("Open Drone ID Wi-Fi beacon: encode/decode, bounds and malformed cases passed");
}
