#include "../ESP32-DIV/WifiGhost.h"
#include <assert.h>
#include <stdio.h>
#include <vector>

static std::vector<uint8_t> beacon(bool hidden) {
  std::vector<uint8_t> f(36, 0);
  f[0] = 0x80;
  if (hidden) {
    f.push_back(0); f.push_back(0);
  } else {
    f.push_back(0); f.push_back(3); f.push_back('L'); f.push_back('A'); f.push_back('B');
  }
  return f;
}

int main() {
  wifi_ghost::Observation event;
  auto hidden = beacon(true);
  assert(wifi_ghost::parse(hidden.data(), hidden.size(), event));
  assert(event.kind == wifi_ghost::Kind::Beacon && event.hiddenSsid);

  auto visible = beacon(false);
  assert(wifi_ghost::parse(visible.data(), visible.size(), event));
  assert(event.kind == wifi_ghost::Kind::Beacon && !event.hiddenSsid);

  std::vector<uint8_t> probeRequest(24, 0);
  probeRequest[0] = 0x40;
  assert(wifi_ghost::parse(probeRequest.data(), probeRequest.size(), event));
  assert(event.kind == wifi_ghost::Kind::ProbeRequest);

  auto response = beacon(false);
  response[0] = 0x50;
  assert(wifi_ghost::parse(response.data(), response.size(), event));
  assert(event.kind == wifi_ghost::Kind::ProbeResponse);

  auto malformed = beacon(true);
  malformed[37] = 9;
  assert(!wifi_ghost::parse(malformed.data(), malformed.size(), event));
  assert(event.kind == wifi_ghost::Kind::None);
  auto dataFrame = beacon(true);
  dataFrame[0] = 0x08;
  assert(!wifi_ghost::parse(dataFrame.data(), dataFrame.size(), event));
  assert(!wifi_ghost::parse(nullptr, 0, event));

  wifi_ghost::Totals totals;
  wifi_ghost::observe(totals, {wifi_ghost::Kind::Beacon, true});
  wifi_ghost::observe(totals, {wifi_ghost::Kind::Beacon, false});
  wifi_ghost::observe(totals, {wifi_ghost::Kind::ProbeResponse, false});
  wifi_ghost::observe(totals, {wifi_ghost::Kind::ProbeRequest, false});
  assert(totals.beaconFrames == 2 && totals.hiddenBeaconFrames == 1);
  assert(totals.probeResponses == 1 && totals.probeRequests == 1);
  totals.probeRequests = UINT32_MAX;
  wifi_ghost::observe(totals, {wifi_ghost::Kind::ProbeRequest, false});
  assert(totals.probeRequests == UINT32_MAX);

  puts("Ghost Detector parser: hidden/visible beacons, probes, malformed frames and saturation passed");
  return 0;
}
