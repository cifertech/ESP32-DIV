#include "config.h"
#include "Cc1101Probe.h"
#include "SubSweep.h"
#include <new>

#ifndef FEATURE_TEXT
#define FEATURE_TEXT ORANGE
#endif

namespace SubSweep {
namespace {

const uint32_t kBand[] = { 300000000, 315000000, 390000000, 433920000, 868350000, 915000000 };
const uint8_t kBandN = ARRAY_SIZE(kBand);
const uint32_t kHopMs = 120;
const uint16_t kRawMax = 512;

Mode s_mode = FREQ_SCAN;
bool s_run = false;
uint8_t s_idx = 0;
uint32_t s_lastHop = 0;
uint32_t s_saveSeq = 0;
uint16_t* s_raw = nullptr;
uint16_t s_rawN = 0;
int s_minRssi = 0;
int s_maxRssi = -128;
int32_t s_sumRssi = 0;
uint16_t s_samples = 0;
bool s_bugActive = false;
bool s_ready = false;

bool initCc1101Rx() {
  reclaimSharedSpiBus();
  holdSdInactiveOnSharedSpi();
  if (!cc1101Probe()) {
    return false;
  }
  ELECHOUSE_cc1101.setSpiPin(CC1101_SCK, CC1101_MISO, CC1101_MOSI, CC1101_CS);
  ELECHOUSE_cc1101.setGDO(CC1101_GDO0, CC1101_GDO2);
  ELECHOUSE_cc1101.Init();
  ELECHOUSE_cc1101.setCCMode(0);
  ELECHOUSE_cc1101.setModulation(0);
  ELECHOUSE_cc1101.setRxBW(500.0);
  ELECHOUSE_cc1101.setMHZ(kBand[s_idx] / 1000000.0f);
  ELECHOUSE_cc1101.SetRx();
  return true;
}

void tune(uint8_t i) {
  ELECHOUSE_cc1101.setSidle();
  ELECHOUSE_cc1101.setMHZ(kBand[i] / 1000000.0f);
  ELECHOUSE_cc1101.SetRx();
}

const char* modeName() {
  switch (s_mode) {
    case FREQ_SCAN: return "Freq Scan";
    case MULTI_FREQ: return "Multi-Freq";
    case FZ_ANALYZER: return "FZ Analyzer";
    case RAW_REC: return "RAW Recorder";
    case PROTOVIEW: return "ProtoView";
    default: return "Bug Sweeper";
  }
}

void updateNav() {
  setTouchNavLabels("Exit", nullptr, s_run ? "Stop" : "Start", nullptr, nullptr);
  redrawTouchButtonBar();
}

void showStatusLine(const char* msg, uint16_t color) {
  const int w = tft.width();
  tft.fillRect(0, 140, w, 24, TFT_BLACK);
  tft.setTextFont(2);
  tft.setTextSize(1);
  tft.setTextColor(color, TFT_BLACK);
  tft.setCursor(6, 144);
  tft.print(msg);
}

void drawBand() {
  const int w = tft.width();
  const int barMaxW = w - 12;
  const int bottomY = touchNavContentBottomY();
  const int clearH = (bottomY > 60) ? (bottomY - 60) : 140;
  tft.fillRect(0, 60, w, min(clearH, 80), TFT_BLACK);

  tft.setTextFont(2);
  tft.setTextSize(1);
  tft.setTextColor(TFT_WHITE, TFT_BLACK);
  tft.setCursor(6, 66);
  tft.printf("%.2f MHz", kBand[s_idx] / 1000000.0f);

  const int rssi = ELECHOUSE_cc1101.getRssi();
  const int barW = constrain(::map(rssi, -110, -30, 0, barMaxW), 0, barMaxW);
  tft.fillRect(6, 92, barW, 14, FEATURE_TEXT);
  tft.setCursor(6, 114);
  tft.printf("RSSI %d dBm", rssi);

  if (s_mode == PROTOVIEW) {
    if (s_samples == 0 || rssi < s_minRssi) s_minRssi = rssi;
    if (s_samples == 0 || rssi > s_maxRssi) s_maxRssi = rssi;
    if (s_samples < 65535) {
      s_sumRssi += rssi;
      s_samples++;
    }
    char buf[40];
    snprintf(buf, sizeof(buf), "min %d avg %ld max %d",
             s_minRssi, (long)(s_sumRssi / (int32_t)s_samples), s_maxRssi);
    showStatusLine(buf, TFT_WHITE);
  }
}

void flushRawToSd() {
  if (!s_raw || s_rawN == 0) return;
  // CC1101 and SD share SPI on ESP32-DIV V2; park CC1101 before remounting SD.
  if (s_ready) {
    ELECHOUSE_cc1101.setSidle();
  }
  pinMode(CC1101_CS, OUTPUT);
  digitalWrite(CC1101_CS, HIGH);
  restoreSdAfterSharedSpi();

  if (!isSDCardAvailable()) {
    showStatusLine("No SD card", UI_WARN);
  } else {
    if (!SD.exists("/subghz")) SD.mkdir("/subghz");
    char path[56];
    do {
      snprintf(path, sizeof(path), "/subghz/raw_%lu_%lu.bin",
               (unsigned long)millis(), (unsigned long)s_saveSeq++);
    } while (SD.exists(path));
    File f = SD.open(path, FILE_WRITE);
    if (f) {
      f.write(reinterpret_cast<const uint8_t*>(s_raw), s_rawN * sizeof(s_raw[0]));
      f.close();
      showStatusLine("Saved raw buffer", UI_OK);
    } else {
      showStatusLine("SD write failed", UI_WARN);
    }
  }

  if (!initCc1101Rx()) {
    s_ready = false;
    s_run = false;
    updateNav();
    showStatusLine("CC1101 lost", UI_WARN);
  }
}

}  // namespace

void setup(Mode m) {
  s_mode = m;
  s_run = false;
  s_ready = false;
  s_idx = 0;
  s_rawN = 0;
  s_lastHop = 0;
  s_samples = 0;
  s_minRssi = 0;
  s_maxRssi = -128;
  s_sumRssi = 0;
  s_bugActive = false;

  if (s_raw) {
    delete[] s_raw;
    s_raw = nullptr;
  }

  pauseBackgroundRadioTasks();
  if (!initCc1101Rx()) {
    showFeatureUnavailable(modeName(), "CC1101 not found.");
    return;
  }
  s_ready = true;
  if (s_mode == RAW_REC) {
    s_raw = new (std::nothrow) uint16_t[kRawMax];
  }

  featureClearContent(TFT_BLACK);
  drawStatusBar(currentBatteryVoltage, true);
  tft.setTextFont(2);
  tft.setTextSize(1);
  tft.setTextColor(FEATURE_TEXT, TFT_BLACK);
  tft.setCursor(6, 30);
  tft.print(modeName());
  drawBand();
  showStatusLine((s_mode == RAW_REC && !s_raw) ? "Out of memory" : "Idle - press Start",
                 (s_mode == RAW_REC && !s_raw) ? UI_WARN : UI_DIM_TEXT);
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
  if (isButtonPressedEdge(BTN_SELECT)) {
    s_run = !s_run;
    updateNav();
    showStatusLine(s_run ? "Scanning..." : "Paused", s_run ? UI_OK : UI_DIM_TEXT);
  }
  if (!s_run) {
    delay(15);
    return;
  }

  const uint32_t now = millis();
  if (now - s_lastHop >= kHopMs) {
    s_lastHop = now;
    s_idx = (s_idx + 1) % kBandN;
    tune(s_idx);
    drawBand();
  }

  if (s_mode == RAW_REC && s_raw && s_rawN < kRawMax) {
    s_raw[s_rawN++] = (uint16_t)constrain(ELECHOUSE_cc1101.getRssi() + 128, 0, 255);
    if (s_rawN == kRawMax) {
      flushRawToSd();
      s_rawN = 0;
    }
  }

  if (s_mode == BUG_SWEEPER) {
    const bool hit = ELECHOUSE_cc1101.getRssi() > -75;
    if (hit != s_bugActive) {
      s_bugActive = hit;
      showStatusLine(hit ? "ACTIVE signal > -75 dBm" : "Quiet", hit ? TFT_RED : UI_DIM_TEXT);
    }
  }

  delay(5);
}

void exit() {
  s_run = false;
  delete[] s_raw;
  s_raw = nullptr;
  if (s_ready) {
    ELECHOUSE_cc1101.setSidle();
    s_ready = false;
  }
  pinMode(CC1101_CS, OUTPUT);
  digitalWrite(CC1101_CS, HIGH);
  restoreSdAfterSharedSpi();
}

}  // namespace SubSweep
