#include "config.h"
#include "SettingsExtra.h"
#include "SettingsStore.h"

#ifndef FEATURE_TEXT
#define FEATURE_TEXT ORANGE
#endif

namespace {

Preferences s_p;
bool s_open = false;
unsigned long s_lastTouch = 0;

bool ensure() {
  if (!s_open) {
    s_open = s_p.begin("divx", false);
  }
  return s_open;
}

}  // namespace

namespace SettingsExtra {

uint8_t screenTimeout() {
  if (!ensure()) return 30;
  return s_p.getUChar("tmo", 30);
}

void setScreenTimeout(uint8_t s) {
  if (!ensure()) return;
  s_p.putUChar("tmo", s);
}

bool ledEnabled() {
  return settings().neopixelEnabled;
}

void setLedEnabled(bool e) {
  settings().neopixelEnabled = e;
  settingsSave();
}

uint8_t region() {
  if (!ensure()) return 0;
  return s_p.getUChar("rgn", 0);
}

void setRegion(uint8_t r) {
  if (!ensure()) return;
  s_p.putUChar("rgn", r % 3);
}

void touch() {
  s_lastTouch = millis();
}

void licenseScreen() {
  featureClearContent(UI_BG);
  drawStatusBar(currentBatteryVoltage, true);
  tft.setTextFont(2);
  tft.setTextSize(1);
  tft.setTextColor(FEATURE_TEXT, UI_BG);
  tft.setCursor(6, 36);
  tft.print("License");
  tft.setTextColor(UI_TEXT, UI_BG);
  tft.setCursor(6, 66);
  tft.print("MIT License");
  tft.setCursor(6, 90);
  tft.print("Based on CiferTech/ESP32-DIV");
  tft.setCursor(6, 114);
  tft.print("Fork: deoviron3d/ESP32-DIV");
  tft.setTextColor(UI_DIM_TEXT, UI_BG);
  tft.setCursor(6, 154);
  tft.print("Third-party notices in");
  tft.setCursor(6, 174);
  tft.print("docs/third-party/");
}

}  // namespace SettingsExtra
