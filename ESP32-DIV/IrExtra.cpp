#include "config.h"
#include "IrExtra.h"
#include "SignalTables.h"
#include <IRremoteESP8266.h>
#include <IRsend.h>

#ifndef FEATURE_TEXT
#define FEATURE_TEXT ORANGE
#endif

namespace {

IRsend s_ir(IR_TX_PIN);
uint8_t s_i = 0;
bool s_run = false;
unsigned long s_t = 0;

void updateNav() {
  setTouchNavLabels("Exit", nullptr, s_run ? "Stop" : "Start", nullptr, "Brand");
  redrawTouchButtonBar();
}

void drawBrand() {
  tft.fillRect(0, 62, tft.width(), 44, TFT_BLACK);
  tft.setTextFont(2);
  tft.setTextSize(1);
  tft.setTextColor(s_run ? UI_WARN : TFT_WHITE, TFT_BLACK);
  tft.setCursor(6, 64);
  tft.print(kHvac[s_i].brand);
  tft.setTextFont(1);
  tft.setTextColor(UI_DIM_TEXT, TFT_BLACK);
  tft.setCursor(6, 86);
  tft.printf("NEC 0x%04X / 0x%02X %s",
             (unsigned)kHvac[s_i].addr,
             (unsigned)kHvac[s_i].cmd,
             s_run ? "(TX)" : "(idle)");
}

}  // namespace

namespace IrExtra {

void hvacSetup() {
  s_ir.begin();
  s_i = 0;
  s_run = false;
  s_t = 0;
  featureClearContent(TFT_BLACK);
  drawStatusBar(currentBatteryVoltage, true);
  tft.setTextFont(2);
  tft.setTextSize(1);
  tft.setTextColor(FEATURE_TEXT, TFT_BLACK);
  tft.setCursor(6, 30);
  tft.print("HVAC Controller");
  drawBrand();
  tft.setTextFont(1);
  tft.setTextColor(UI_DIM_TEXT, TFT_BLACK);
  tft.setCursor(6, 118);
  tft.print("Candidate NEC codes (unverified).");
  updateNav();
}

void hvacLoop() {
  updateStatusBar();
  maintainTouchNavBar();
  if (feature_exit_requested) return;
  if (isButtonPressedEdge(BTN_LEFT)) {
    feature_exit_requested = true;
    return;
  }
  if (isButtonPressedEdge(BTN_RIGHT)) {
    s_i = (s_i + 1) % ARRAY_SIZE(kHvac);
    drawBrand();
  }
  if (isButtonPressedEdge(BTN_SELECT)) {
    s_run = !s_run;
    drawBrand();
    updateNav();
  }
  if (!s_run || millis() - s_t < 700) {
    delay(15);
    return;
  }
  s_t = millis();
  s_ir.sendNEC(s_ir.encodeNEC(kHvac[s_i].addr, kHvac[s_i].cmd), 32);
}

void hvacExit() {
  s_run = false;
  // On ESP32-DIV V2, IR_TX_PIN (GPIO 14) is shared with nRF24 #3 CE.
  // Skip releasing when IR_TX_PIN aliases SD_CS (e.g. V1 GPIO 5).
#if (!defined(SD_CS) || (IR_TX_PIN != SD_CS)) && (!defined(CSN_PIN_1) || (IR_TX_PIN != CSN_PIN_1))
  pinMode(IR_TX_PIN, INPUT);
#endif
}

}  // namespace IrExtra
