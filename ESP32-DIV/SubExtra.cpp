#include "config.h"
#include "Cc1101Probe.h"
#include "SubExtra.h"
#include "SignalTables.h"
#include <RCSwitch.h>

#ifndef FEATURE_TEXT
#define FEATURE_TEXT ORANGE
#endif

namespace {

RCSwitch sw;
uint8_t s_i = 0;
uint8_t s_walk = 0;
bool s_run = false;
bool s_ready = false;
unsigned long s_t = 0;

void updateNav() {
  setTouchNavLabels("Exit", nullptr, s_run ? "Stop" : "Start", nullptr, "Next");
  redrawTouchButtonBar();
}

bool beginTx(float mhz) {
  pauseBackgroundRadioTasks();
  reclaimSharedSpiBus();
  holdSdInactiveOnSharedSpi();
  if (!cc1101Probe()) {
    return false;
  }
  ELECHOUSE_cc1101.setSpiPin(CC1101_SCK, CC1101_MISO, CC1101_MOSI, CC1101_CS);
  ELECHOUSE_cc1101.setGDO(CC1101_GDO0, CC1101_GDO2);
  ELECHOUSE_cc1101.Init();
  ELECHOUSE_cc1101.setSidle();
  ELECHOUSE_cc1101.setCCMode(0);
  ELECHOUSE_cc1101.setModulation(0);
  ELECHOUSE_cc1101.setMHZ(mhz);
  ELECHOUSE_cc1101.SetTx();
  pinMode(SUBGHZ_TX_PIN, OUTPUT);
  digitalWrite(SUBGHZ_TX_PIN, LOW);
  sw.enableTransmit(SUBGHZ_TX_PIN);
  sw.setProtocol(1);
  sw.setRepeatTransmit(4);
  return true;
}

void drawHeader(const char* title, const char* note) {
  featureClearContent(TFT_BLACK);
  drawStatusBar(currentBatteryVoltage, true);
  tft.setTextFont(2);
  tft.setTextSize(1);
  tft.setTextColor(FEATURE_TEXT, TFT_BLACK);
  tft.setCursor(6, 30);
  tft.print(title);
  tft.setTextFont(1);
  tft.setTextColor(UI_DIM_TEXT, TFT_BLACK);
  tft.setCursor(6, 120);
  tft.print(note);
  updateNav();
}

void drawLine(int y, const char* text, uint16_t color = TFT_WHITE) {
  tft.fillRect(0, y, tft.width(), 22, TFT_BLACK);
  tft.setTextFont(2);
  tft.setTextSize(1);
  tft.setTextColor(color, TFT_BLACK);
  tft.setCursor(6, y + 2);
  tft.print(text);
}

void endTx() {
  s_run = false;
  if (s_ready) {
    sw.disableTransmit();
    pinMode(SUBGHZ_TX_PIN, INPUT);
    ELECHOUSE_cc1101.setSidle();
    s_ready = false;
  }
  pinMode(CC1101_CS, OUTPUT);
  digitalWrite(CC1101_CS, HIGH);
  restoreSdAfterSharedSpi();
}

}  // namespace

namespace SubExtra {

void teslaSetup() {
  s_i = 0;
  s_run = false;
  s_ready = false;
  s_t = 0;
  if (!beginTx(315.0f)) {
    showFeatureUnavailable("Tesla Charge Port", "CC1101 not found.");
    return;
  }
  s_ready = true;
  drawHeader("Tesla Charge Port", "Placeholder OOK table (unverified)");
  char buf[32];
  snprintf(buf, sizeof(buf), "code %u / %u", (unsigned)(s_i + 1), (unsigned)ARRAY_SIZE(kTeslaPort));
  drawLine(62, buf);
}

void teslaLoop() {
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
  if (isButtonPressedEdge(BTN_RIGHT)) {
    s_i = (s_i + 1) % ARRAY_SIZE(kTeslaPort);
    char buf[32];
    snprintf(buf, sizeof(buf), "code %u / %u", (unsigned)(s_i + 1), (unsigned)ARRAY_SIZE(kTeslaPort));
    drawLine(62, buf);
  }
  if (isButtonPressedEdge(BTN_SELECT)) {
    s_run = !s_run;
    updateNav();
  }
  if (!s_run || millis() - s_t < 900) {
    delay(15);
    return;
  }
  s_t = millis();
  char buf[32];
  snprintf(buf, sizeof(buf), "TX code %u", (unsigned)(s_i + 1));
  drawLine(62, buf, UI_WARN);
  sw.send(kTeslaPort[s_i], kTeslaBits);
}

void teslaExit() { endTx(); }

void doorbellSetup() {
  s_i = 0;
  s_walk = 0;
  s_run = false;
  s_ready = false;
  s_t = 0;
  if (!beginTx(433.92f)) {
    showFeatureUnavailable("Doorbell Brute", "CC1101 not found.");
    return;
  }
  s_ready = true;
  drawHeader("Doorbell Brute", "Placeholder OOK table (unverified)");
  drawLine(62, kDoorbells[s_i].brand);
  drawLine(86, "walk 0 / 255", UI_DIM_TEXT);
}

void doorbellLoop() {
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
  if (isButtonPressedEdge(BTN_RIGHT)) {
    s_i = (s_i + 1) % ARRAY_SIZE(kDoorbells);
    s_walk = 0;
    drawLine(62, kDoorbells[s_i].brand);
    drawLine(86, "walk 0 / 255", UI_DIM_TEXT);
  }
  if (isButtonPressedEdge(BTN_SELECT)) {
    s_run = !s_run;
    updateNav();
  }
  if (!s_run || millis() - s_t < 250) {
    delay(15);
    return;
  }
  s_t = millis();
  drawLine(62, kDoorbells[s_i].brand, UI_WARN);
  char buf[32];
  snprintf(buf, sizeof(buf), "walk %u / 255", (unsigned)s_walk);
  drawLine(86, buf);
  sw.send(kDoorbells[s_i].prefix | s_walk, kDoorbells[s_i].bits);
  s_walk = (uint8_t)(s_walk + 1);
}

void doorbellExit() { endTx(); }

void garageSetup() {
  s_i = 0;
  s_run = false;
  s_ready = false;
  s_t = 0;
  if (!beginTx(315.0f)) {
    showFeatureUnavailable("Garage Protocols", "CC1101 not found.");
    return;
  }
  s_ready = true;
  drawHeader("Garage Protocols", "Placeholder OOK table (unverified)");
  drawLine(62, kGarage[s_i].brand);
}

void garageLoop() {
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
  if (isButtonPressedEdge(BTN_RIGHT)) {
    s_i = (s_i + 1) % ARRAY_SIZE(kGarage);
    drawLine(62, kGarage[s_i].brand);
  }
  if (isButtonPressedEdge(BTN_SELECT)) {
    s_run = !s_run;
    updateNav();
  }
  if (!s_run || millis() - s_t < 800) {
    delay(15);
    return;
  }
  s_t = millis();
  drawLine(62, kGarage[s_i].brand, UI_WARN);
  sw.send(kGarage[s_i].code, kGarage[s_i].bits);
}

void garageExit() { endTx(); }

}  // namespace SubExtra
