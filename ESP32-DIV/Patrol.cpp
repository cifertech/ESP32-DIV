#include "config.h"
#include "Patrol.h"
#include <Preferences.h>
#include <string.h>

#ifndef FEATURE_TEXT
#define FEATURE_TEXT ORANGE
#endif

namespace WifiScan {
void pauseBackgroundWifiScan();
void resumeBackgroundWifiScan();
}

#ifndef PATROL_LED_PIN
#define PATROL_LED_PIN 2
#endif

namespace {
struct Hit { char label[18]; char detail[20]; int8_t rssi; };
Hit s_log[5]{};
uint8_t s_logN = 0;
uint8_t s_score = 0;
uint8_t s_threshold = 4;
bool s_mute = false;
bool s_alert = false;
uint32_t s_lastObservationMs = 0;
uint32_t s_blink = 0;
bool s_bleReady = false;
#ifndef PATROL_WIDE
#define PATROL_WIDE 1
#endif
#ifndef PATROL_SG_RISE
#define PATROL_SG_RISE 12
#endif
#if PATROL_WIDE
// Patrol uses the optional third nRF24 footprint and the board's configured CC1101.
RF24 s_patrolNrf(NRF24_SCAN_CE, NRF24_SCAN_CSN, 8000000);
bool s_ccReady = false;
bool s_nrfReady = false;
uint8_t s_wideCycle = 0;
int16_t s_sgFloor[4] = {-95, -95, -95, -95};
const uint32_t kPatrolSgHz[] = {315000000UL, 433920000UL, 868350000UL, 915000000UL};
const uint8_t kPatrol24Channels[] = {2, 12, 22, 32, 42, 52, 62, 72, 82};
#endif
Preferences s_preferences;
bool s_preferencesOpen = false;
uint8_t s_wifiCount = 0, s_bleCount = 0, s_sgElevated = 0, s_nrfCarrierCh = 0;
int8_t s_wifiPeak = -127, s_blePeak = -127;
float s_wifiFloor = 0.0f, s_bleFloor = 0.0f, s_nrfFloor = 0.0f;
uint8_t s_baselineSamples = 0;

void pushHit(const char* label, const char* detail, int8_t rssi) {
  s_lastObservationMs = millis();
  for (uint8_t i = 0; i < s_logN; ++i) {
    if (strcmp(s_log[i].label, label) == 0) {
      strncpy(s_log[i].detail, detail, sizeof(s_log[i].detail) - 1);
      s_log[i].detail[sizeof(s_log[i].detail) - 1] = '\0';
      s_log[i].rssi = rssi;
      return;
    }
  }
  const uint8_t count = min(static_cast<int>(s_logN) + 1, 5);
  for (uint8_t i = count - 1; i > 0; --i) s_log[i] = s_log[i - 1];
  strncpy(s_log[0].label, label, sizeof(s_log[0].label) - 1);
  s_log[0].label[sizeof(s_log[0].label) - 1] = '\0';
  strncpy(s_log[0].detail, detail, sizeof(s_log[0].detail) - 1);
  s_log[0].detail[sizeof(s_log[0].detail) - 1] = '\0';
  s_log[0].rssi = rssi;
  s_logN = count;
}

void drawHeader() {
  tft.fillScreen(TFT_BLACK);
  drawStatusBar(currentBatteryVoltage, true);
  tft.setTextFont(2);
  tft.setTextSize(1);
  tft.setTextColor(FEATURE_TEXT, TFT_BLACK);
  tft.setCursor(6, 30);
  tft.print("RF Activity");
  tft.setTextFont(1);
  tft.setTextColor(UI_DIM_TEXT, TFT_BLACK);
  tft.setCursor(6, 54);
  tft.printf("Level %u / %u%s", s_score, s_threshold, s_mute ? " mute" : "");
#if PATROL_WIDE
  tft.setTextColor(UI_DIM_TEXT, TFT_BLACK);
  tft.setCursor(max(6, tft.width() - 70), 54);
  tft.printf("%s%s", s_ccReady ? "SG " : "", s_nrfReady ? "24" : "");
#endif
}

void drawBody() {
  const int bottom = touchNavContentBottomY();
  tft.fillRect(0, 72, tft.width(), max(0, bottom - 72), TFT_BLACK);
  tft.setTextFont(1);
  tft.setTextSize(1);
  tft.setTextColor(s_alert ? UI_WARN : UI_OK, TFT_BLACK);
  tft.setCursor(6, 76);
  tft.print(s_alert ? "ELEVATED ACTIVITY" : (s_baselineSamples < 5 ? "Calibrating baseline" : "Monitoring"));
  const int width = constrain(static_cast<int>(s_score) * 20, 0, 200);
  tft.fillRect(6, 96, min(200, tft.width() - 12), 9, UI_LINE);
  if (width > 0) tft.fillRect(6, 96, min(width, tft.width() - 12), 9, s_alert ? UI_WARN : FEATURE_TEXT);
  for (uint8_t i = 0; i < s_logN; ++i) {
    const int y = 118 + i * 18;
    if (y + 14 >= bottom) break;
    tft.setTextColor(TFT_WHITE, TFT_BLACK);
    tft.setCursor(6, y);
    if (s_log[i].rssi > -127) {
      tft.printf("%s  %s  %d dBm", s_log[i].label, s_log[i].detail, static_cast<int>(s_log[i].rssi));
    } else {
      tft.printf("%s  %s", s_log[i].label, s_log[i].detail);
    }
  }
}

void scanBle() {
  s_bleCount = 0;
  s_blePeak = -127;
  if (!s_bleReady) return;
  BLEScan* scanner = BLEDevice::getScan();
  if (!scanner) return;
  scanner->setActiveScan(false);
  scanner->setInterval(100);
  scanner->setWindow(99);
  BLEScanResults results = scanner->start(1, false);
  const int count = results.getCount();
  for (int i = 0; i < count; ++i) {
    const int rssi = results.getDevice(i).getRSSI();
    if (s_bleCount < 255) ++s_bleCount;
    if (rssi > s_blePeak) s_blePeak = static_cast<int8_t>(rssi);
  }
  if (s_bleCount) {
    char detail[20];
    snprintf(detail, sizeof(detail), "%u adv, peak %d", s_bleCount, s_blePeak);
    pushHit("BLE", detail, s_blePeak);
  }
  scanner->clearResults();
}

void scanWifi() {
  s_wifiCount = 0;
  s_wifiPeak = -127;
  // Explicitly request passive scans: do not send probe requests.
  const int count = WiFi.scanNetworks(false, true, true, 120, 0);
  if (count < 0) return;
  s_wifiCount = static_cast<uint8_t>(min(count, 255));
  for (int i = 0; i < count && i < 32; ++i) {
    const int rssi = WiFi.RSSI(i);
    if (rssi > s_wifiPeak) s_wifiPeak = static_cast<int8_t>(rssi);
  }
  if (s_wifiCount) {
    char detail[20];
    snprintf(detail, sizeof(detail), "%u AP, peak %d", s_wifiCount, s_wifiPeak);
    pushHit("Wi-Fi", detail, s_wifiPeak);
  }
  WiFi.scanDelete();
}

void updateActivityScore() {
  if (s_baselineSamples < 5) {
    const float n = static_cast<float>(s_baselineSamples + 1);
    s_wifiFloor += (static_cast<float>(s_wifiCount) - s_wifiFloor) / n;
    s_bleFloor += (static_cast<float>(s_bleCount) - s_bleFloor) / n;
    s_nrfFloor += (static_cast<float>(s_nrfCarrierCh) - s_nrfFloor) / n;
    ++s_baselineSamples;
    s_score = 0;
    s_sgElevated = 0;
    return;
  }

  const int wifiExcess = max(0, static_cast<int>(s_wifiCount) - static_cast<int>(s_wifiFloor) - 3);
  const int bleExcess = max(0, static_cast<int>(s_bleCount) - static_cast<int>(s_bleFloor) - 5);
  const int nrfExcess = max(0, static_cast<int>(s_nrfCarrierCh) - static_cast<int>(s_nrfFloor) - 2);
  const int score = min(3, (wifiExcess + 2) / 3) +
                    min(3, (bleExcess + 3) / 4) +
                    min(2, static_cast<int>(s_sgElevated)) +
                    min(2, nrfExcess);
  s_score = static_cast<uint8_t>(min(10, score));

  // Slowly follow normal activity so a short burst stands out without letting
  // one anomalous sample immediately redefine the local baseline.
  constexpr float kFloorAlpha = 0.05f;
  s_wifiFloor += (static_cast<float>(s_wifiCount) - s_wifiFloor) * kFloorAlpha;
  s_bleFloor += (static_cast<float>(s_bleCount) - s_bleFloor) * kFloorAlpha;
  s_nrfFloor += (static_cast<float>(s_nrfCarrierCh) - s_nrfFloor) * kFloorAlpha;
  s_sgElevated = 0;
}

#if PATROL_WIDE
void scanPatrolSubGHz() {
  s_sgElevated = 0;
  for (uint8_t i = 0; i < ARRAY_SIZE(kPatrolSgHz); ++i) {
    ELECHOUSE_cc1101.setMHZ(kPatrolSgHz[i] / 1000000.0f);
    ELECHOUSE_cc1101.SetRx();
    delay(3);
    const int16_t rssi = static_cast<int16_t>(ELECHOUSE_cc1101.getRssi());
    const int16_t priorFloor = s_sgFloor[i];
    s_sgFloor[i] = rssi < priorFloor
        ? static_cast<int16_t>((priorFloor * 3 + rssi) / 4)
        : static_cast<int16_t>((priorFloor * 31 + rssi) / 32);
    if (rssi > priorFloor + PATROL_SG_RISE) {
      char detail[12];
      snprintf(detail, sizeof(detail), "%lu.%02lu MHz",
          static_cast<unsigned long>(kPatrolSgHz[i] / 1000000UL),
          static_cast<unsigned long>((kPatrolSgHz[i] / 10000UL) % 100UL));
      ++s_sgElevated;
      pushHit("Sub-GHz", detail, static_cast<int8_t>(rssi));
    }
  }
  ELECHOUSE_cc1101.setSidle();
}

void scanPatrol24GHz() {
  uint8_t carriers = 0;
  for (uint8_t channel : kPatrol24Channels) {
    s_patrolNrf.setChannel(channel);
    s_patrolNrf.startListening();
    delayMicroseconds(200);
    if (s_patrolNrf.testCarrier()) ++carriers;
    s_patrolNrf.stopListening();
  }
  s_nrfCarrierCh = carriers;
  if (carriers) {
    char detail[20];
    snprintf(detail, sizeof(detail), "%u/%u carrier", carriers,
        static_cast<unsigned>(ARRAY_SIZE(kPatrol24Channels)));
    pushHit("2.4 GHz", detail, -127);
  }
}
#endif

void updateAlert() {
  const bool wasAlert = s_alert;
  s_alert = s_score >= s_threshold;
  if (s_alert) {
    if (millis() - s_blink >= 125) {
      s_blink = millis();
      const bool on = ((millis() / 125) & 1u) != 0;
#if PATROL_LED_PIN >= 0
      digitalWrite(PATROL_LED_PIN, on ? HIGH : LOW);
#endif
#if defined(BUZZER_PIN) && BUZZER_PIN >= 0
      if (on && !s_mute) tone(BUZZER_PIN, 2600, 50);
#endif
      setBrightness(on ? BKL_LEVEL_MAX : BKL_LEVEL_MIN);
    }
  } else {
#if PATROL_LED_PIN >= 0
    digitalWrite(PATROL_LED_PIN, LOW);
#endif
    setBrightness(settings().brightness);
    if (s_logN && static_cast<uint32_t>(millis() - s_lastObservationMs) > 5000u) s_logN = 0;
  }
  if (wasAlert != s_alert) drawHeader();
}
}  // namespace

namespace Patrol {
void setup() {
#if PATROL_LED_PIN >= 0
  pinMode(PATROL_LED_PIN, OUTPUT);
  digitalWrite(PATROL_LED_PIN, LOW);
#endif
  if (!s_preferencesOpen) {
    s_preferencesOpen = s_preferences.begin("patrol", false);
  }
  if (s_preferencesOpen) {
    s_threshold = constrain(s_preferences.getUChar("thr", 4), 1, 10);
    s_mute = s_preferences.getBool("mute", false);
  }
  s_score = 0;
  s_logN = 0;
  s_baselineSamples = 0;
  s_wifiFloor = s_bleFloor = s_nrfFloor = 0.0f;
  s_wifiCount = s_bleCount = s_sgElevated = s_nrfCarrierCh = 0;
  s_wifiPeak = s_blePeak = -127;
#if PATROL_WIDE
  for (int16_t& floor : s_sgFloor) floor = -95;
  s_wideCycle = 0;
#endif
  s_alert = false;
  s_lastObservationMs = 0;

  WifiScan::pauseBackgroundWifiScan();
  pauseBackgroundRadioTasks();
  WiFi.mode(WIFI_STA);
  WiFi.disconnect(false, false);
  s_bleReady = ensureBleStackReady();
#if PATROL_WIDE
  reclaimSharedSpiBus();
  pinMode(CC1101_CS, OUTPUT);
  digitalWrite(CC1101_CS, HIGH);
  ELECHOUSE_cc1101.setSpiPin(CC1101_SCK, CC1101_MISO, CC1101_MOSI, CC1101_CS);
  ELECHOUSE_cc1101.setGDO(CC1101_GDO0, CC1101_GDO2);
  ELECHOUSE_cc1101.Init();
  s_ccReady = ELECHOUSE_cc1101.getCC1101();
  if (s_ccReady) {
    ELECHOUSE_cc1101.setCCMode(0);
    ELECHOUSE_cc1101.setModulation(0);
    ELECHOUSE_cc1101.setRxBW(500.0);
  }
  SPI.begin(NRF24_SPI_SCK, NRF24_SPI_MISO, NRF24_SPI_MOSI, NRF24_SPI_SS);
  s_nrfReady = s_patrolNrf.begin();
  if (s_nrfReady) {
    s_patrolNrf.setAutoAck(false);
    s_nrfReady = s_patrolNrf.setDataRate(RF24_1MBPS);
  }
  if (!s_nrfReady) s_patrolNrf.powerDown();
#endif
  drawHeader();
  drawBody();
  setTouchNavLabels("Exit", "Thr-", "Mute", "Thr+", nullptr);
  redrawTouchButtonBar();
}

void loop() {
  updateStatusBar();
  maintainTouchNavBar();
  if (feature_exit_requested || isButtonPressedEdge(BTN_LEFT)) {
    feature_exit_requested = true;
    return;
  }
  if (isButtonPressedEdge(BTN_UP)) {
    s_threshold = min(10, static_cast<int>(s_threshold) + 1);
    drawHeader();
    drawBody();
  }
  if (isButtonPressedEdge(BTN_DOWN)) {
    s_threshold = max(1, static_cast<int>(s_threshold) - 1);
    drawHeader();
    drawBody();
  }
  if (isButtonPressedEdge(BTN_SELECT)) {
    s_mute = !s_mute;
    drawHeader();
  }

  scanBle();
  scanWifi();
#if PATROL_WIDE
  // Rotate long SPI-based sweeps so neither monopolizes the UI scan cycle.
  if ((s_wideCycle & 1u) == 0 && s_ccReady) scanPatrolSubGHz();
  if ((s_wideCycle & 1u) != 0 && s_nrfReady) scanPatrol24GHz();
  ++s_wideCycle;
#endif
  updateActivityScore();
  updateAlert();
  drawBody();
  delay(10);
}

void exit() {
  if (s_preferencesOpen) {
    s_preferences.putUChar("thr", s_threshold);
    s_preferences.putBool("mute", s_mute);
    s_preferences.end();
    s_preferencesOpen = false;
  }
#if PATROL_LED_PIN >= 0
  digitalWrite(PATROL_LED_PIN, LOW);
#endif
  setBrightness(settings().brightness);
  if (BLEDevice::getScan()) {
    BLEDevice::getScan()->stop();
    BLEDevice::getScan()->clearResults();
  }
  WiFi.scanDelete();
  WiFi.mode(WIFI_OFF);
#if PATROL_WIDE
  if (s_ccReady) ELECHOUSE_cc1101.setSidle();
  if (s_nrfReady) s_patrolNrf.powerDown();
  s_ccReady = false;
  s_nrfReady = false;
#endif
  WifiScan::resumeBackgroundWifiScan();
  restoreSdAfterSharedSpi();
}
}  // namespace Patrol
