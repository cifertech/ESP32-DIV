#include "config.h"
#include "BleExtra.h"
#include "SignalTables.h"
#include <esp_random.h>
#include <new>

#ifndef FEATURE_TEXT
#define FEATURE_TEXT ORANGE
#endif

namespace {

constexpr uint8_t kMaxHits = 11;
constexpr int kListTop = 68;
constexpr int kRowH = 16;

struct Hit {
  char label[16];
  char name[24];
  int8_t rssi;
};

Hit* s_hits = nullptr;
uint8_t s_hitN = 0;
bool s_run = false;
bool s_bleReady = false;
bool s_advActive = false;
unsigned long s_last = 0;

void updateNav(const char* centerLabel) {
  setTouchNavLabels("Exit", nullptr, centerLabel, nullptr, nullptr);
  redrawTouchButtonBar();
}

void drawRow(uint8_t idx) {
  if (!s_hits) return;
  const int y = kListTop + idx * kRowH;
  if (y + kRowH > touchNavContentBottomY()) return;
  tft.fillRect(0, y, tft.width(), kRowH, TFT_BLACK);
  tft.setTextFont(1);
  tft.setTextSize(1);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  char line[44];
  snprintf(line, sizeof(line), "%-10.10s %-14.14s %4d",
           s_hits[idx].label, s_hits[idx].name, (int)s_hits[idx].rssi);
  tft.setCursor(4, y + 4);
  tft.print(line);
}

void clearList() {
  s_hitN = 0;
  const int bottomY = touchNavContentBottomY();
  const int h = (bottomY > kListTop) ? (bottomY - kListTop) : 180;
  tft.fillRect(0, kListTop, tft.width(), h, TFT_BLACK);
}

void addHit(const char* label, const char* name, int8_t rssi) {
  if (!s_hits) return;
  for (uint8_t i = 0; i < s_hitN; i++) {
    if (!strcmp(s_hits[i].name, name)) {
      s_hits[i].rssi = rssi;
      drawRow(i);
      return;
    }
  }
  if (s_hitN >= kMaxHits) return;
  strncpy(s_hits[s_hitN].label, label, sizeof(s_hits[s_hitN].label) - 1);
  s_hits[s_hitN].label[sizeof(s_hits[s_hitN].label) - 1] = '\0';
  strncpy(s_hits[s_hitN].name, name, sizeof(s_hits[s_hitN].name) - 1);
  s_hits[s_hitN].name[sizeof(s_hits[s_hitN].name) - 1] = '\0';
  s_hits[s_hitN].rssi = rssi;
  drawRow(s_hitN);
  s_hitN++;
}

void header(const char* t, const char* sub) {
  featureClearContent(TFT_BLACK);
  drawStatusBar(currentBatteryVoltage, true);
  tft.setTextFont(2);
  tft.setTextSize(1);
  tft.setTextColor(FEATURE_TEXT, TFT_BLACK);
  tft.setCursor(6, 30);
  tft.print(t);
  tft.setTextFont(1);
  tft.setTextColor(UI_DIM_TEXT, TFT_BLACK);
  tft.setCursor(6, 52);
  tft.print(sub);
}

void scanClass(const BleSig* tbl, uint8_t n) {
  BLEScan* s = BLEDevice::getScan();
  if (!s) return;
  s->setActiveScan(false);
  s->setInterval(100);
  s->setWindow(99);
  // NimBLE-Arduino 1.4.x returns BLEScanResults by value (not a pointer).
  BLEScanResults r = s->start(1, false);
  for (int i = 0; i < r.getCount(); i++) {
    BLEAdvertisedDevice d = r.getDevice(i);
    if (!d.haveName()) continue;
    String nm = d.getName().c_str();
    for (uint8_t k = 0; k < n; k++) {
      if (nm.indexOf(tbl[k].needle) >= 0) {
        addHit(tbl[k].label, nm.c_str(), (int8_t)d.getRSSI());
        break;
      }
    }
  }
  s->clearResults();
}

void scanAllDevices() {
  BLEScan* s = BLEDevice::getScan();
  if (!s) return;
  s->setActiveScan(true);
  s->setInterval(100);
  s->setWindow(99);
  BLEScanResults r = s->start(1, false);
  for (int i = 0; i < r.getCount(); i++) {
    BLEAdvertisedDevice d = r.getDevice(i);
    String nm = d.haveName() ? d.getName().c_str() : d.getAddress().toString().c_str();
    addHit(d.haveServiceUUID() ? "SVC" : "DEV", nm.c_str(), (int8_t)d.getRSSI());
  }
  s->clearResults();
}

void listSetup(const char* title, const char* note) {
  s_run = false;
  s_advActive = false;
  s_last = 0;
  if (!s_hits) {
    s_hits = new (std::nothrow) Hit[kMaxHits];
  }
  pauseBackgroundRadioTasks();
  BleScan::exit();
  s_bleReady = s_hits ? ensureBleStackReady() : false;
  header(title, note);
  clearList();
  if (!s_hits) {
    tft.setCursor(6, kListTop + 4);
    tft.setTextColor(UI_WARN, TFT_BLACK);
    tft.print("Out of memory");
  } else if (!s_bleReady) {
    tft.setCursor(6, kListTop + 4);
    tft.setTextColor(UI_WARN, TFT_BLACK);
    tft.print("BLE init failed");
  }
  updateNav("Start");
}

void listLoop(const BleSig* tbl, uint8_t n, uint16_t waitMs) {
  updateStatusBar();
  maintainTouchNavBar();
  if (feature_exit_requested) return;
  if (isButtonPressedEdge(BTN_LEFT)) {
    feature_exit_requested = true;
    return;
  }
  if (!s_bleReady) {
    delay(15);
    return;
  }
  if (isButtonPressedEdge(BTN_SELECT)) {
    s_run = !s_run;
    updateNav(s_run ? "Stop" : "Start");
  }
  if (!s_run || millis() - s_last < waitMs) {
    delay(15);
    return;
  }
  s_last = millis();
  scanClass(tbl, n);
}

void stopScan() {
  s_run = false;
  if (s_bleReady) {
    BLEScan* s = BLEDevice::getScan();
    if (s) s->stop();
  }
  delete[] s_hits;
  s_hits = nullptr;
  s_hitN = 0;
}

}  // namespace

namespace BleExtra {

void trackerSetup() { listSetup("Tracker Detector", "Name match only (spoofable)"); }
void trackerLoop() { listLoop(kBleTrackers, ARRAY_SIZE(kBleTrackers), 2000); }
void trackerExit() { stopScan(); }

void cameraSetup() { listSetup("Camera Finder", "Name match only (spoofable)"); }
void cameraLoop() { listLoop(kBleCameras, ARRAY_SIZE(kBleCameras), 2000); }
void cameraExit() { stopScan(); }

void flockSetup() { listSetup("Flock Detect", "Name match only (spoofable)"); }
void flockLoop() { listLoop(kFlockSigs, ARRAY_SIZE(kFlockSigs), 3000); }
void flockExit() { stopScan(); }

void pwnSetup() { listSetup("Pwnagotchi Detect", "Active name scan (spoofable)"); }
void pwnLoop() {
  updateStatusBar();
  maintainTouchNavBar();
  if (feature_exit_requested) return;
  if (isButtonPressedEdge(BTN_LEFT)) {
    feature_exit_requested = true;
    return;
  }
  if (!s_bleReady) {
    delay(15);
    return;
  }
  if (isButtonPressedEdge(BTN_SELECT)) {
    s_run = !s_run;
    updateNav(s_run ? "Stop" : "Start");
  }
  if (!s_run || millis() - s_last < 2500) {
    delay(15);
    return;
  }
  s_last = millis();
  BLEScan* s = BLEDevice::getScan();
  if (!s) return;
  s->setActiveScan(true);
  BLEScanResults r = s->start(1, false);
  for (int i = 0; i < r.getCount(); i++) {
    BLEAdvertisedDevice d = r.getDevice(i);
    if (!d.haveName()) continue;
    String nm = d.getName().c_str();
    for (const char* p : kPwnagotchiNames) {
      if (nm.indexOf(p) >= 0) {
        addHit("PWN", nm.c_str(), (int8_t)d.getRSSI());
        break;
      }
    }
  }
  s->clearResults();
}
void pwnExit() { stopScan(); }

void gattSetup() {
  listSetup("GATT Explorer", "Press Scan for nearby BLE list");
  updateNav("Scan");
}
void gattLoop() {
  updateStatusBar();
  maintainTouchNavBar();
  if (feature_exit_requested) return;
  if (isButtonPressedEdge(BTN_LEFT)) {
    feature_exit_requested = true;
    return;
  }
  if (!s_bleReady) {
    delay(15);
    return;
  }
  if (isButtonPressedEdge(BTN_SELECT)) {
    clearList();
    scanAllDevices();
  }
  delay(15);
}
void gattExit() { stopScan(); }

void fuzzSetup() {
  s_run = false;
  s_advActive = false;
  pauseBackgroundRadioTasks();
  BleScan::exit();
  s_bleReady = ensureBleStackReady();
  header("BLE Fuzzer", "Random mfr AD frames (auth only)");
  if (!s_bleReady) {
    tft.setCursor(6, kListTop + 4);
    tft.setTextColor(UI_WARN, TFT_BLACK);
    tft.print("BLE init failed");
  } else {
    tft.setCursor(6, kListTop + 4);
    tft.setTextColor(UI_DIM_TEXT, TFT_BLACK);
    tft.print("Idle - press Start");
  }
  updateNav("Start");
}

void fuzzLoop() {
  updateStatusBar();
  maintainTouchNavBar();
  if (feature_exit_requested) return;
  if (isButtonPressedEdge(BTN_LEFT)) {
    feature_exit_requested = true;
    return;
  }
  if (!s_bleReady) {
    delay(15);
    return;
  }
  if (isButtonPressedEdge(BTN_SELECT)) {
    s_run = !s_run;
    if (!s_run && s_advActive) {
      BLEAdvertising* a = BLEDevice::getAdvertising();
      if (a) a->stop();
      s_advActive = false;
    }
    tft.fillRect(0, kListTop, tft.width(), 20, TFT_BLACK);
    tft.setCursor(6, kListTop + 4);
    tft.setTextColor(s_run ? UI_WARN : UI_DIM_TEXT, TFT_BLACK);
    tft.print(s_run ? "Advertising random AD..." : "Stopped");
    updateNav(s_run ? "Stop" : "Start");
  }
  if (!s_run) {
    delay(15);
    return;
  }

  // Valid TLV AD layout (30 bytes <= 31-byte legacy BLE adv limit):
  //   [0..2]  Flags (0x02, 0x01, flags)
  //   [3..29] Manufacturer Specific Data (0x1A, 0xFF, 25 random bytes)
  uint8_t p[30];
  p[0] = 0x02;
  p[1] = 0x01;
  p[2] = (uint8_t)(0x02 | (esp_random() & 0x04));
  p[3] = 0x1A;
  p[4] = 0xFF;
  esp_fill_random(p + 5, sizeof(p) - 5);

  BLEAdvertisementData d;
  d.addData(std::string(reinterpret_cast<const char*>(p), sizeof(p)));
  BLEAdvertising* a = BLEDevice::getAdvertising();
  if (a) {
    a->stop();
    a->setAdvertisementData(d);
    a->start();
    s_advActive = true;
  }
  delay(30);
}

void fuzzExit() {
  s_run = false;
  if (s_bleReady && s_advActive) {
    BLEAdvertising* a = BLEDevice::getAdvertising();
    if (a) a->stop();
  }
  s_advActive = false;
}

}  // namespace BleExtra
