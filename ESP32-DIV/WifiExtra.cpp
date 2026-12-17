#include "config.h"
#include "WifiExtra.h"
#include "Eapol.h"
#include "StationTracker.h"

#ifndef FEATURE_TEXT
#define FEATURE_TEXT ORANGE
#endif

namespace {

uint32_t s_exportSeq = 0;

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

}  // namespace WifiExtra
