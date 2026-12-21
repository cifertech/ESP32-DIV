#include "config.h"
#include "Cc1101Probe.h"
#include "SubDecoders.h"

#ifndef FEATURE_TEXT
#define FEATURE_TEXT ORANGE
#endif

namespace SubDecoders {
namespace {

Kind s_kind = TPMS;
const uint32_t kFreq[] = { 315000000, 433920000, 915000000 };
const uint8_t kFreqN = ARRAY_SIZE(kFreq);
uint8_t s_fi = 0;
bool s_run = false;
bool s_ready = false;
uint8_t s_overflows = 0;

uint8_t crc8(const uint8_t* d, uint8_t n) {
  uint8_t c = 0;
  for (uint8_t i = 0; i < n; i++) {
    uint8_t b = d[i];
    for (uint8_t k = 0; k < 8; k++) {
      c = ((c ^ b) & 1) ? ((c >> 1) ^ 0x8C) : (c >> 1);
      b >>= 1;
    }
  }
  return c;
}

void drawFreq() {
  tft.fillRect(0, 60, tft.width(), 24, TFT_BLACK);
  tft.setTextFont(2);
  tft.setTextSize(1);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setCursor(6, 64);
  tft.printf("%.2f MHz", kFreq[s_fi] / 1000000.0f);
}

void show(const char* s, uint16_t color = TFT_GREEN) {
  tft.fillRect(0, 120, tft.width(), 26, TFT_BLACK);
  tft.setTextFont(2);
  tft.setTextSize(1);
  tft.setTextColor(color, TFT_BLACK);
  tft.setCursor(6, 124);
  tft.print(s);
}

void updateNav() {
  setTouchNavLabels("Exit", nullptr, s_run ? "Stop" : "Start", nullptr, "Freq");
  redrawTouchButtonBar();
}

bool initRadio() {
  reclaimSharedSpiBus();
  holdSdInactiveOnSharedSpi();
  if (!cc1101Probe()) {
    return false;
  }
  ELECHOUSE_cc1101.setSpiPin(CC1101_SCK, CC1101_MISO, CC1101_MOSI, CC1101_CS);
  ELECHOUSE_cc1101.setGDO(CC1101_GDO0, CC1101_GDO2);
  ELECHOUSE_cc1101.Init();
  ELECHOUSE_cc1101.setCCMode(1);
  ELECHOUSE_cc1101.setModulation(2);
  ELECHOUSE_cc1101.setMHZ(kFreq[s_fi] / 1000000.0f);
  ELECHOUSE_cc1101.SetRx();
  return true;
}

}  // namespace

void setup(Kind k) {
  static const char* const kNames[] = { "TPMS", "Weather", "Smart Meter", "Sensors", "Relay Det" };
  s_kind = k;
  s_fi = 0;
  s_run = false;
  s_ready = false;
  s_overflows = 0;

  pauseBackgroundRadioTasks();
  if (!initRadio()) {
    showFeatureUnavailable(kNames[s_kind], "CC1101 not found.");
    return;
  }
  s_ready = true;

  featureClearContent(TFT_BLACK);
  drawStatusBar(currentBatteryVoltage, true);
  tft.setTextFont(2);
  tft.setTextSize(1);
  tft.setTextColor(FEATURE_TEXT, TFT_BLACK);
  tft.setCursor(6, 30);
  tft.print(kNames[s_kind]);
  drawFreq();
  tft.setTextFont(1);
  tft.setTextColor(UI_DIM_TEXT, TFT_BLACK);
  tft.setCursor(6, 92);
  tft.print("Generic FIFO decoder (unverified)");
  show("Idle - press Start", UI_DIM_TEXT);
  updateNav();
}

void loop() {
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
    s_fi = (s_fi + 1) % kFreqN;
    ELECHOUSE_cc1101.setSidle();
    ELECHOUSE_cc1101.setMHZ(kFreq[s_fi] / 1000000.0f);
    ELECHOUSE_cc1101.SetRx();
    drawFreq();
  }
  if (isButtonPressedEdge(BTN_SELECT)) {
    s_run = !s_run;
    updateNav();
    show(s_run ? "Listening..." : "Paused", s_run ? TFT_WHITE : UI_DIM_TEXT);
  }
  if (!s_run) {
    delay(15);
    return;
  }

  const uint8_t status = ELECHOUSE_cc1101.SpiReadStatus(CC1101_RXBYTES);
  if (status & 0x80) {
    // RX FIFO overflow: flush and re-enter RX; cap repeated faults.
    if (++s_overflows >= 5) {
      s_run = false;
      s_ready = false;
      updateNav();
      show("RX FIFO fault", UI_WARN);
      return;
    }
    ELECHOUSE_cc1101.setSidle();
    ELECHOUSE_cc1101.SpiStrobe(CC1101_SFRX);
    ELECHOUSE_cc1101.SetRx();
    delay(5);
    return;
  }
  s_overflows = 0;
  uint8_t n = status & 0x7F;
  if (!n) {
    delay(10);
    return;
  }

  uint8_t buf[32] = {0};
  n = min(n, (uint8_t)sizeof(buf));
  for (uint8_t i = 0; i < n; i++) {
    buf[i] = ELECHOUSE_cc1101.SpiReadReg(CC1101_RXFIFO);
  }

  char b[48];
  switch (s_kind) {
    case TPMS:
      if (n >= 5) {
        snprintf(b, sizeof(b), "%02X%02X%02X press %u", buf[1], buf[2], buf[3], buf[4]);
        show(b);
      }
      break;
    case WEATHER:
      if (n >= 5 && crc8(buf, n - 1) == buf[n - 1]) {
        snprintf(b, sizeof(b), "%dC %u%%", (int)buf[2] - 40, buf[3]);
        show(b);
      }
      break;
    case METER:
      if (n >= 8) {
        snprintf(b, sizeof(b), "ID %02X%02X%02X", buf[1], buf[2], buf[3]);
        show(b);
      }
      break;
    case SENSORS:
      if (n >= 4) {
        snprintf(b, sizeof(b), "%s %02X%02X", (buf[1] & 1) ? "OPEN" : "SHUT", buf[2], buf[3]);
        show(b);
      }
      break;
    default:
      if (n >= 6) show("PAIR - possible relay", UI_WARN);
      break;
  }
  delay(5);
}

void exit() {
  s_run = false;
  if (s_ready) {
    ELECHOUSE_cc1101.setSidle();
    s_ready = false;
  }
  pinMode(CC1101_CS, OUTPUT);
  digitalWrite(CC1101_CS, HIGH);
  restoreSdAfterSharedSpi();
}

}  // namespace SubDecoders
