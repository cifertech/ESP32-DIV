#pragma once
// WiFi.h — mock Arduino Wi-Fi API used only for host compilation tests.
//
// Implements just enough of the ESP32 WiFi object for SpectraSurvey.ino to
// compile and for tests to inject scan results. It performs no real scans.

#include <cstddef>
#include <cstdint>
#include <vector>

enum wifi_mode_t { WIFI_OFF = 0, WIFI_STA = 1, WIFI_AP = 2 };

class MockWiFi {
 public:
  void mode(wifi_mode_t) {}
  void disconnect() {}

  // Passive-scan signature used by the sketch: scanNetworks(async, passive).
  int scanNetworks(bool async = false, bool show_hidden = false) {
    (void)async;
    (void)show_hidden;
    scans++;
    return static_cast<int>(channels.size());
  }

  int channel(int i) const {
    if (i < 0 || i >= static_cast<int>(channels.size())) return 0;
    return channels[static_cast<size_t>(i)];
  }

  void scanDelete() { channels.clear(); }

  // Test hooks.
  std::vector<int> channels;
  int scans = 0;
};

extern MockWiFi WiFi;
