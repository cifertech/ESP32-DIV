#include "config.h"
#include "WifiExtra.h"
#include "Eapol.h"
#include "StationTracker.h"
#include "WifiGhost.h"
#include <esp_wifi.h>
#include <nvs_flash.h>
#include <tcpip_adapter.h>
#include <freertos/FreeRTOS.h>
#include <freertos/portmacro.h>

namespace WifiScan {
void pauseBackgroundWifiScan();
void resumeBackgroundWifiScan();
}

#ifndef FEATURE_TEXT
#define FEATURE_TEXT ORANGE
#endif

namespace {

uint32_t s_exportSeq = 0;
portMUX_TYPE s_ghostMux = portMUX_INITIALIZER_UNLOCKED;
wifi_ghost::Totals s_ghostTotals{};
volatile bool s_ghostPaused = false;
volatile bool s_ghostActive = false;
uint8_t s_ghostChannel = 1;
int8_t s_ghostLastRssi = -127;
uint8_t s_ghostLastChannel = 0;
uint32_t s_ghostLastHopMs = 0;
uint32_t s_ghostLastDrawMs = 0;
bool s_ghostReady = false;

void ghostRx(void* buffer, wifi_promiscuous_pkt_type_t type) {
  if (!s_ghostActive || type != WIFI_PKT_MGMT || !buffer) return;
  const auto* packet = static_cast<const wifi_promiscuous_pkt_t*>(buffer);
  const size_t reported = packet->rx_ctrl.sig_len;
  const size_t frameLen = reported >= 4 ? reported - 4 : reported; // strip ESP-IDF FCS
  wifi_ghost::Observation event{};
  if (!wifi_ghost::parse(packet->payload, frameLen, event)) return;
  portENTER_CRITICAL(&s_ghostMux);
  wifi_ghost::observe(s_ghostTotals, event);
  s_ghostLastRssi = static_cast<int8_t>(packet->rx_ctrl.rssi);
  s_ghostLastChannel = static_cast<uint8_t>(packet->rx_ctrl.channel);
  portEXIT_CRITICAL(&s_ghostMux);
}

bool startGhostCapture() {
  WifiScan::pauseBackgroundWifiScan();
  pauseBackgroundRadioTasks();
  const esp_err_t nvs = nvs_flash_init();
  if (nvs != ESP_OK && nvs != ESP_ERR_INVALID_STATE) {
    WifiScan::resumeBackgroundWifiScan();
    return false;
  }

  wifi_mode_t mode = WIFI_MODE_NULL;
  const esp_err_t getMode = esp_wifi_get_mode(&mode);
  if (getMode == ESP_ERR_WIFI_NOT_INIT) {
    tcpip_adapter_init();
    wifi_init_config_t config = WIFI_INIT_CONFIG_DEFAULT();
    if (esp_wifi_init(&config) != ESP_OK ||
        esp_wifi_set_storage(WIFI_STORAGE_RAM) != ESP_OK ||
        esp_wifi_set_mode(WIFI_MODE_NULL) != ESP_OK ||
        esp_wifi_start() != ESP_OK) {
      WifiScan::resumeBackgroundWifiScan();
      return false;
    }
  } else if (getMode != ESP_OK || esp_wifi_set_mode(WIFI_MODE_NULL) != ESP_OK) {
    WifiScan::resumeBackgroundWifiScan();
    return false;
  }

  wifi_promiscuous_filter_t filter{};
  filter.filter_mask = WIFI_PROMIS_FILTER_MASK_MGMT;
  if (esp_wifi_set_promiscuous_filter(&filter) != ESP_OK ||
      esp_wifi_set_promiscuous_rx_cb(ghostRx) != ESP_OK ||
      esp_wifi_set_channel(s_ghostChannel, WIFI_SECOND_CHAN_NONE) != ESP_OK ||
      esp_wifi_set_promiscuous(true) != ESP_OK) {
    esp_wifi_set_promiscuous(false);
    esp_wifi_set_promiscuous_rx_cb(nullptr);
    WifiScan::resumeBackgroundWifiScan();
    return false;
  }
  s_ghostActive = true;
  return true;
}

void drawGhostScreen() {
  wifi_ghost::Totals totals{};
  int8_t rssi;
  uint8_t channel;
  portENTER_CRITICAL(&s_ghostMux);
  totals = s_ghostTotals;
  rssi = s_ghostLastRssi;
  channel = s_ghostLastChannel;
  portEXIT_CRITICAL(&s_ghostMux);

  featureClearContent(TFT_BLACK);
  drawStatusBar(currentBatteryVoltage, true);
  tft.setTextFont(2);
  tft.setTextSize(1);
  tft.setTextColor(FEATURE_TEXT, TFT_BLACK);
  tft.setCursor(6, 30);
  tft.print("Ghost Detector");
  tft.setTextFont(1);
  tft.setTextColor(UI_TEXT, TFT_BLACK);
  tft.setCursor(6, 58);
  tft.printf("%s · passive 2.4 GHz · ch %u", s_ghostPaused ? "Paused" : "Listening", (unsigned)s_ghostChannel);
  tft.setCursor(6, 78);
  tft.printf("Hidden-SSID beacon frames: %lu", (unsigned long)totals.hiddenBeaconFrames);
  tft.setCursor(6, 96);
  tft.printf("All beacon frames: %lu", (unsigned long)totals.beaconFrames);
  tft.setCursor(6, 114);
  tft.printf("Probe responses: %lu", (unsigned long)totals.probeResponses);
  tft.setCursor(6, 132);
  tft.printf("Probe requests: %lu (aggregate)", (unsigned long)totals.probeRequests);
  tft.setCursor(6, 150);
  tft.printf("Last signal: %d dBm, ch %u", (int)rssi, (unsigned)channel);
  tft.setTextColor(UI_DIM_TEXT, TFT_BLACK);
  tft.setCursor(6, 184);
  tft.print("Counts are frames, not unique APs.");
  tft.setCursor(6, 200);
  tft.print("No MAC or SSID data is retained.");
  tft.setCursor(6, 216);
  tft.print("Passive receive only; no probes sent.");
  setTouchNavLabels("Exit", nullptr, s_ghostPaused ? "Resume" : "Pause", nullptr, "Hop");
  redrawTouchButtonBar();
}

void hdr(const char* t) {
  featureClearContent(TFT_BLACK);
  drawStatusBar(currentBatteryVoltage, true);
  tft.setTextFont(2);
  tft.setTextSize(1);
  tft.setTextColor(FEATURE_TEXT, TFT_BLACK);
  tft.setCursor(6, 30);
  tft.print(t);
}

void renderStations() {
  const int bottomY = touchNavContentBottomY();
  const int h = (bottomY > 56) ? (bottomY - 56) : 180;
  tft.fillRect(0, 56, tft.width(), h, TFT_BLACK);

  const size_t n = PacketMonitor::getStationCount();
  tft.setTextFont(1);
  tft.setTextSize(1);
  if (n == 0) {
    tft.setTextColor(UI_DIM_TEXT, TFT_BLACK);
    tft.setCursor(6, 62);
    tft.print("No stations observed yet.");
    tft.setCursor(6, 78);
    tft.print("Run WiFi > Packet Monitor first.");
    return;
  }

  size_t row = 0;
  for (size_t i = 0; i < station_tracker::Table::capacity && row < 12; ++i) {
    const station_tracker::Table::Entry* e = PacketMonitor::getStationAt(i);
    if (!e) continue;
    const int y = 60 + (int)row * 16;
    if (y + 14 > bottomY) break;
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setCursor(4, y);
    tft.printf("%02X:%02X:%02X:%02X:%02X:%02X c%u r%u/a%u",
               e->station[0], e->station[1], e->station[2],
               e->station[3], e->station[4], e->station[5],
               (unsigned)e->channel,
               (unsigned)e->requests,
               (unsigned)e->accepted);
    row++;
  }
}

}  // namespace

namespace WifiExtra {

void stationSetup() {
  hdr("Station Tracker");
  renderStations();
  setTouchNavLabels("Exit", nullptr, "Refresh", nullptr, nullptr);
  redrawTouchButtonBar();
}

void stationLoop() {
  updateStatusBar();
  maintainTouchNavBar();
  if (feature_exit_requested) return;
  if (isButtonPressedEdge(BTN_LEFT)) {
    feature_exit_requested = true;
    return;
  }
  if (isButtonPressedEdge(BTN_SELECT)) {
    renderStations();
  }
  delay(20);
}

void stationExit() {}

// Writes one hashcat mode 22000 line per PMKID tuple captured during the last
// Packet Monitor session. Never overwrites existing files.
// Format: WPA*01*PMKID(32 hex)*MACAP(12 hex)*MACCLIENT(12 hex)*ESSID***
// ESSID is left empty because M1 frames do not carry it.
void hashExportSetup() {
  hdr("Hash Export");
  setTouchNavLabels("Exit", nullptr, nullptr, nullptr, nullptr);
  redrawTouchButtonBar();

  const size_t n = PacketMonitor::getPmkidCount();
  tft.setTextFont(2);
  tft.setTextSize(1);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setCursor(6, 62);
  tft.printf("PMKID tuples: %u", (unsigned)n);

  if (n == 0) {
    tft.setTextFont(1);
    tft.setTextColor(UI_DIM_TEXT, TFT_BLACK);
    tft.setCursor(6, 92);
    tft.print("Run WiFi > Packet Monitor first.");
    return;
  }

  if (!isSDCardAvailable()) {
    tft.setCursor(6, 92);
    tft.setTextColor(UI_WARN, TFT_BLACK);
    tft.print("No SD card available");
    return;
  }

  if (!SD.exists("/wifi")) SD.mkdir("/wifi");
  char path[48];
  do {
    snprintf(path, sizeof(path), "/wifi/hash_%lu_%lu.22000",
             (unsigned long)millis(), (unsigned long)s_exportSeq++);
  } while (SD.exists(path));

  File f = SD.open(path, FILE_WRITE);
  if (!f) {
    tft.setCursor(6, 92);
    tft.setTextColor(UI_WARN, TFT_BLACK);
    tft.print("SD write failed");
    return;
  }

  size_t written = 0;
  for (size_t i = 0; i < n; ++i) {
    const eapol::Pmkid* p = PacketMonitor::getPmkidAt(i);
    if (!p) continue;
    f.print("WPA*01*");
    for (size_t k = 0; k < sizeof(p->value); ++k) f.printf("%02x", p->value[k]);
    f.print("*");
    for (size_t k = 0; k < sizeof(p->bssid); ++k) f.printf("%02x", p->bssid[k]);
    f.print("*");
    for (size_t k = 0; k < sizeof(p->station); ++k) f.printf("%02x", p->station[k]);
    f.println("****");
    written++;
  }
  f.close();

  tft.setTextFont(1);
  tft.setTextColor(UI_OK, TFT_BLACK);
  tft.setCursor(6, 92);
  tft.printf("Wrote %u line(s):", (unsigned)written);
  tft.setCursor(6, 108);
  tft.print(path);
  tft.setTextColor(UI_DIM_TEXT, TFT_BLACK);
  tft.setCursor(6, 128);
  tft.print("ESSID empty (not in M1 frames).");
}

void hashExportLoop() {
  updateStatusBar();
  maintainTouchNavBar();
  if (feature_exit_requested) return;
  if (isButtonPressedEdge(BTN_LEFT)) {
    feature_exit_requested = true;
    return;
  }
  delay(20);
}

void hashExportExit() {}

void ghostSetup() {
  s_ghostActive = false;
  s_ghostPaused = false;
  s_ghostReady = false;
  s_ghostChannel = 1;
  s_ghostLastRssi = -127;
  s_ghostLastChannel = 0;
  s_ghostLastHopMs = millis();
  s_ghostLastDrawMs = 0;
  portENTER_CRITICAL(&s_ghostMux);
  s_ghostTotals = wifi_ghost::Totals{};
  portEXIT_CRITICAL(&s_ghostMux);

  hdr("Ghost Detector");
  if (!startGhostCapture()) {
    WifiScan::resumeBackgroundWifiScan();
    showFeatureUnavailable("Ghost Detector", "Passive Wi-Fi capture unavailable.");
    return;
  }
  s_ghostReady = true;
  drawGhostScreen();
}

void ghostLoop() {
  updateStatusBar();
  maintainTouchNavBar();
  if (!s_ghostReady || feature_exit_requested) return;
  if (isButtonPressedEdge(BTN_LEFT)) {
    feature_exit_requested = true;
    return;
  }
  if (isButtonPressedEdge(BTN_SELECT)) {
    s_ghostPaused = !s_ghostPaused;
    if (esp_wifi_set_promiscuous(!s_ghostPaused) != ESP_OK) {
      feature_exit_requested = true;
      return;
    }
    drawGhostScreen();
  }
  const uint32_t now = millis();
  if (!s_ghostPaused && (isButtonPressedEdge(BTN_RIGHT) || now - s_ghostLastHopMs >= 350u)) {
    esp_wifi_set_promiscuous(false);
    s_ghostChannel = s_ghostChannel >= 11 ? 1 : static_cast<uint8_t>(s_ghostChannel + 1);
    if (esp_wifi_set_channel(s_ghostChannel, WIFI_SECOND_CHAN_NONE) != ESP_OK ||
        esp_wifi_set_promiscuous(true) != ESP_OK) {
      feature_exit_requested = true;
      return;
    }
    s_ghostLastHopMs = now;
  }
  if (now - s_ghostLastDrawMs >= 500u) {
    drawGhostScreen();
    s_ghostLastDrawMs = now;
  }
  delay(10);
}

void ghostExit() {
  s_ghostActive = false;
  esp_wifi_set_promiscuous(false);
  esp_wifi_set_promiscuous_rx_cb(nullptr);
  WifiScan::resumeBackgroundWifiScan();
  s_ghostReady = false;
}

}  // namespace WifiExtra
