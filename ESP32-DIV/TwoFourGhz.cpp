#include "config.h"
#include "TwoFourGhz.h"
#include "OffensiveMode.h"
#include <new>

#ifndef FEATURE_TEXT
#define FEATURE_TEXT ORANGE
#endif

namespace {

// Use the board's primary nRF24 pin pair (GPIO 15/4 on ESP32-DIV V2).
// Never hardcode (9, 10): on V2 GPIO 9 is PCF8574 SCL and GPIO 10 is SD_CS.
RF24 nrfA(CE_PIN_1, CSN_PIN_1);
uint8_t* s_peak = nullptr;
uint8_t s_cur = 0;
unsigned long s_hop = 0;
bool s_ready = false;
bool s_run = false;
bool s_txActive = false;
uint8_t s_scanIdx = 0;

const uint8_t kDroneCh[] = { 20, 25, 40, 45, 60, 65, 80, 85 };
const uint8_t kWifiCamCh[] = { 2, 7, 12, 17, 22, 27, 32 };

constexpr int kSpecTop = 64;
constexpr int kSpecBottom = 252;
constexpr int kSpecMaxH = kSpecBottom - kSpecTop;

bool nrfBegin(RF24& r) {
  holdSdInactiveOnSharedSpi();
  reclaimSharedSpiBus();
#if !TOUCH_SHARES_TFT_SPI && defined(NRF24_SPI_SCK) && defined(NRF24_SPI_MISO) && defined(NRF24_SPI_MOSI)
  SPI.end();
  SPI.begin(NRF24_SPI_SCK, NRF24_SPI_MISO, NRF24_SPI_MOSI, CSN_PIN_1);
  SPI.setDataMode(SPI_MODE0);
  SPI.setBitOrder(MSBFIRST);
  SPI.setFrequency(4000000);
#endif
  pinMode(CSN_PIN_1, OUTPUT);
  digitalWrite(CSN_PIN_1, HIGH);
  if (!r.begin()) return false;
  r.setAutoAck(false);
  return r.setDataRate(RF24_1MBPS);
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

void drawStatus(const char* msg, uint16_t color) {
  tft.fillRect(0, 64, tft.width(), 24, TFT_BLACK);
  tft.setTextFont(2);
  tft.setTextSize(1);
  tft.setTextColor(color, TFT_BLACK);
  tft.setCursor(6, 66);
  tft.print(msg);
}

bool carrierOn(uint8_t ch) {
  nrfA.setChannel(ch);
  delayMicroseconds(130);
  nrfA.startListening();
  delayMicroseconds(200);
  const bool hit = nrfA.testCarrier();
  nrfA.stopListening();
  return hit;
}

void detectorSetup(const char* title) {
  s_run = false;
  s_ready = false;
  s_txActive = false;
  s_scanIdx = 0;
  s_hop = 0;
  pauseBackgroundRadioTasks();
  if (!nrfBegin(nrfA)) {
    showFeatureUnavailable(title, "nRF24 #1 not found.");
    return;
  }
  s_ready = true;
  hdr(title);
  drawStatus("Idle - press Start", UI_DIM_TEXT);
  setTouchNavLabels("Exit", nullptr, "Start", nullptr, nullptr);
  redrawTouchButtonBar();
}

void commonExit() {
  if (s_txActive && s_ready) {
    nrfA.stopConstCarrier();
    s_txActive = false;
  }
  if (s_ready) {
    nrfA.stopListening();
    nrfA.powerDown();
    s_ready = false;
  }
  s_run = false;
  delete[] s_peak;
  s_peak = nullptr;
  Offensive::resetBudget();
  pinMode(CSN_PIN_1, OUTPUT);
  digitalWrite(CSN_PIN_1, HIGH);
  restoreSdAfterSharedSpi();
}

}  // namespace

namespace TwoFourGhz {

void analyzerSetup() {
  s_run = false;
  s_ready = false;
  s_txActive = false;
  s_cur = 0;
  s_hop = 0;
  pauseBackgroundRadioTasks();
  if (!nrfBegin(nrfA)) {
    showFeatureUnavailable("2.4GHz Analyzer", "nRF24 #1 not found.");
    return;
  }
  s_ready = true;
  if (!s_peak) {
    s_peak = new (std::nothrow) uint8_t[128]();
  }
  if (!s_peak) {
    commonExit();
    showFeatureUnavailable("2.4GHz Analyzer", "Out of memory.");
    return;
  }
  nrfA.startListening();
  memset(s_peak, 0, 128);
  hdr("2.4GHz Analyzer");
  tft.setTextFont(1);
  tft.setTextColor(UI_DIM_TEXT, TFT_BLACK);
  tft.setCursor(6, kSpecBottom + 4);
  tft.print("2400 MHz");
  tft.setCursor(tft.width() - 56, kSpecBottom + 4);
  tft.print("2527 MHz");
  setTouchNavLabels("Exit", nullptr, nullptr, nullptr, nullptr);
  redrawTouchButtonBar();
  s_run = true;
}

void analyzerLoop() {
  updateStatusBar();
  maintainTouchNavBar();
  if (feature_exit_requested) return;
  if (isButtonPressedEdge(BTN_LEFT)) {
    feature_exit_requested = true;
    return;
  }
  if (!s_ready || !s_run || !s_peak) {
    delay(15);
    return;
  }
  if (millis() - s_hop < 4) {
    delay(1);
    return;
  }
  s_hop = millis();

  const uint8_t lvl = carrierOn(s_cur) ? 120 : 0;
  if (lvl > s_peak[s_cur]) s_peak[s_cur] = lvl;
  else if (s_peak[s_cur] >= 2) s_peak[s_cur] -= 2;
  else s_peak[s_cur] = 0;

  const int plotW = tft.width() - 12;
  const int x = 6 + (s_cur * plotW) / 128;
  const int xNext = 6 + ((s_cur + 1) * plotW) / 128;
  const int colW = max(1, xNext - x);
  const int h = (s_peak[s_cur] * kSpecMaxH) / 120;
  tft.fillRect(x, kSpecTop, colW, kSpecMaxH, TFT_BLACK);
  if (h > 0) {
    tft.fillRect(x, kSpecBottom - h, colW, h, FEATURE_TEXT);
  }
  s_cur = (s_cur + 1) & 127;
}

void analyzerExit() { commonExit(); }

void multiSetup() {
  s_run = false;
  s_ready = false;
  s_txActive = false;
  pauseBackgroundRadioTasks();
  if (!nrfBegin(nrfA)) {
    showFeatureUnavailable("Multi-Channel 24", "nRF24 #1 not found.");
    return;
  }
  s_ready = true;
  hdr("Multi-Channel 24");
  tft.setTextFont(1);
  tft.setTextColor(UI_DIM_TEXT, TFT_BLACK);
  tft.setCursor(6, 98);
  tft.print("Single radio: nRF24 #1 ch 37");
  tft.setCursor(6, 114);
  tft.print("Authorized testing only.");

  if (Offensive::autoArm("multi-24")) {
    s_run = true;
    s_txActive = true;
    nrfA.startConstCarrier(RF24_PA_MAX, 37);
    drawStatus("TX active (ch 37)", UI_WARN);
  } else {
    drawStatus("OFF - press Start", UI_DIM_TEXT);
  }
  setTouchNavLabels("Exit", nullptr, s_run ? "Stop" : "Start", nullptr, nullptr);
  redrawTouchButtonBar();
}

void multiLoop() {
  updateStatusBar();
  maintainTouchNavBar();
  if (feature_exit_requested) return;
  if (isButtonPressedEdge(BTN_LEFT)) {
    feature_exit_requested = true;
    return;
  }
  if (!s_ready) {
    delay(15);
    return;
  }
  if (isButtonPressedEdge(BTN_SELECT)) {
    s_run = !s_run;
    if (s_run) {
      nrfA.startConstCarrier(RF24_PA_MAX, 37);
      s_txActive = true;
      drawStatus("TX active (ch 37)", UI_WARN);
    } else {
      if (s_txActive) nrfA.stopConstCarrier();
      s_txActive = false;
      Offensive::resetBudget();
      drawStatus("OFF - press Start", UI_DIM_TEXT);
    }
    setTouchNavLabels("Exit", nullptr, s_run ? "Stop" : "Start", nullptr, nullptr);
    redrawTouchButtonBar();
  }
  if (s_run && Offensive::budgetExpired()) {
    if (s_txActive) nrfA.stopConstCarrier();
    s_txActive = false;
    s_run = false;
    drawStatus("Budget expired - OFF", UI_DIM_TEXT);
    setTouchNavLabels("Exit", nullptr, "Start", nullptr, nullptr);
    redrawTouchButtonBar();
  }
  delay(15);
}

void multiExit() { commonExit(); }

void droneSetup() { detectorSetup("Drone Detector"); }

void droneLoop() {
  updateStatusBar();
  maintainTouchNavBar();
  if (feature_exit_requested) return;
  if (isButtonPressedEdge(BTN_LEFT)) {
    feature_exit_requested = true;
    return;
  }
  if (!s_ready) {
    delay(15);
    return;
  }
  if (isButtonPressedEdge(BTN_SELECT)) {
    s_run = !s_run;
    drawStatus(s_run ? "Scanning..." : "Paused", s_run ? TFT_WHITE : UI_DIM_TEXT);
    setTouchNavLabels("Exit", nullptr, s_run ? "Stop" : "Start", nullptr, nullptr);
    redrawTouchButtonBar();
  }
  if (!s_run || millis() - s_hop < 30) {
    delay(10);
    return;
  }
  s_hop = millis();
  if (carrierOn(kDroneCh[s_scanIdx])) {
    char buf[32];
    snprintf(buf, sizeof(buf), "Carrier RF_CH %u", (unsigned)kDroneCh[s_scanIdx]);
    drawStatus(buf, TFT_RED);
  }
  s_scanIdx = (s_scanIdx + 1) % ARRAY_SIZE(kDroneCh);
}

void droneExit() { commonExit(); }

void wifiCamSetup() { detectorSetup("WiFi Cam Detect"); }

void wifiCamLoop() {
  updateStatusBar();
  maintainTouchNavBar();
  if (feature_exit_requested) return;
  if (isButtonPressedEdge(BTN_LEFT)) {
    feature_exit_requested = true;
    return;
  }
  if (!s_ready) {
    delay(15);
    return;
  }
  if (isButtonPressedEdge(BTN_SELECT)) {
    s_run = !s_run;
    drawStatus(s_run ? "Scanning..." : "Paused", s_run ? TFT_WHITE : UI_DIM_TEXT);
    setTouchNavLabels("Exit", nullptr, s_run ? "Stop" : "Start", nullptr, nullptr);
    redrawTouchButtonBar();
  }
  if (!s_run || millis() - s_hop < 30) {
    delay(10);
    return;
  }
  s_hop = millis();
  if (carrierOn(kWifiCamCh[s_scanIdx])) {
    char buf[36];
    snprintf(buf, sizeof(buf), "Carrier ch %u (hint only)", (unsigned)kWifiCamCh[s_scanIdx]);
    drawStatus(buf, TFT_GREEN);
  }
  s_scanIdx = (s_scanIdx + 1) % ARRAY_SIZE(kWifiCamCh);
}

void wifiCamExit() { commonExit(); }

}  // namespace TwoFourGhz
