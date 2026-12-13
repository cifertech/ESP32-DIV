// Compile check for the Fox Hunt screen (ESP32-DIV/FoxHuntScreen.cpp).
//
// The screen file needs esp_wifi.h and the project's own display stack, none
// of which exist on a host. This file supplies the smallest possible stand-ins
// so the screen is still type-checked here: a wrong signature, a renamed
// helper, or a typo fails on the host instead of in the three-board CI matrix
// twenty minutes later.
//
// It deliberately cannot run -- the stand-ins do nothing. That is the point:
// this is a compile gate, not a behaviour test. Behaviour lives in
// tests/test_main.cpp (testFoxHunt).

#include <cstdint>
#include <cstring>

#include "FoxHunt.h"   // the real interface the screen is checked against

static uint32_t g_millis = 0;
uint32_t millis() { return g_millis; }

#define WIFI_SECOND_CHAN_NONE 0
#define WIFI_STA 1

typedef int wifi_promiscuous_pkt_type_t;

struct wifi_promiscuous_pkt_t {
  struct {
    int8_t rssi;
    uint16_t sig_len;
  } rx_ctrl;
  uint8_t payload[64];
};

struct FakeWifi {
  int scanComplete() { return 0; }
  int RSSI(int) { return -50; }
  int scanNetworks() { return 0; }
  void scanDelete() {}
  uint8_t* BSSID(int) { return nullptr; }
  void mode(int) {}
  void disconnect() {}
};
static FakeWifi WiFi;

int esp_wifi_set_promiscuous(bool) { return 0; }
int esp_wifi_set_channel(int, int) { return 0; }
int esp_wifi_set_promiscuous_rx_cb(void (*)(void*, wifi_promiscuous_pkt_type_t)) {
  return 0;
}

enum { FEATURE_BG = 0, UI_ACCENT = 0, UI_FG = 0, UI_LINE = 0, UI_TEXT = 0, UI_WARN = 0 };
enum { BTN_SELECT = 0 };

struct FakeTft {
  void fillRect(int, int, int, int, int) {}
  void setCursor(int, int) {}
  void setTextColor(int, int) {}
  void setTextSize(int) {}
  void print(const char*) {}
  void print(int) {}
  void printf(const char*, ...) {}
};
static FakeTft tft;

void featureClearContent(int) {}
void drawStatusBar(float, bool) {}
float readBatteryVoltage() { return 4.0f; }
void pauseBackgroundRadioTasks() {}
void setTouchButtonInputEnabled(bool) {}
bool isButtonPressedEdge(int) { return false; }
bool featureExitButtonPressed() { return false; }
bool feature_exit_requested = false;

// The file under test, generated at build time by the runner below with its
// #includes removed (they name the real ESP32 headers). Generated rather than
// committed so it cannot drift from the real source.
#include "foxhunt_screen_under_test.inc"

int main() {
  // Never called in practice: this translation unit exists to compile.
  return 0;
}
