/* Fox Hunt screen: lock onto one MAC and walk toward it.
 *
 * The signal-strength logic is in FoxHunt.h (ported from ESP32Marauder, MIT).
 * This file is the screen: pick a target, then channel-hop while sniffing
 * every management and data frame, and show the strongest reading plus
 * whether it is getting stronger or weaker as the operator moves.
 */
#include "FoxHunt.h"

#include <esp_wifi.h>
#include <string.h>

#include "Touchscreen.h"
#include "shared.h"
#include "utils.h"

namespace FoxHunt {

namespace {

constexpr int kBodyTop = 34;
constexpr int kLeft = 8;
constexpr int kRowH = 26;

uint8_t s_target[foxhunt::kMacSize] = {0};
bool s_haveTarget = false;

/* Shared between the sniffer callback (runs in the WiFi task) and the UI
 * loop. Single-byte and 32-bit values only: aligned reads/writes of these
 * are atomic on Xtensa, so no lock is needed for a value that is only ever
 * displayed. */
volatile int8_t s_lastRssi = 0;
volatile uint32_t s_lastSeenMs = 0;
volatile uint32_t s_hits = 0;
volatile bool s_armed = false;

int8_t s_prevRssi = 0;      /* UI-only: baseline for the trend arrow */
int8_t s_bestRssi = -127;   /* strongest reading since the hunt started */
uint8_t s_channel = 1;
uint32_t s_lastHopMs = 0;
uint32_t s_lastDrawMs = 0;
bool s_finished = false;

constexpr uint32_t kHopIntervalMs = 250;   /* dwell per channel while hunting */
constexpr uint32_t kDrawIntervalMs = 200;  /* screen refresh, not per packet */

/* The sniffer sees every frame on the current channel. Only the source or
 * destination address matching the target counts: for probe requests and
 * beacons the transmitter is in frame[10..15], for frames sent *to* the
 * target it is the receiver at frame[4..9]. Checking both means the hunt
 * works whether the target is an AP or a client. */
void huntSniffer(void* buf, wifi_promiscuous_pkt_type_t type) {
  if (!s_armed) return;
  (void)type;

  const wifi_promiscuous_pkt_t* pkt = (const wifi_promiscuous_pkt_t*)buf;
  if (!pkt) return;

  const uint8_t* frame = pkt->payload;
  const uint16_t len = (uint16_t)pkt->rx_ctrl.sig_len;
  if (!frame || len < 16) return;

  if (!foxhunt::macMatches(s_target, frame + 10) &&
      !foxhunt::macMatches(s_target, frame + 4)) {
    return;
  }

  s_lastRssi = (int8_t)pkt->rx_ctrl.rssi;
  s_lastSeenMs = millis();
  s_hits = s_hits + 1;
}

void drawBars(int x, int y, uint8_t bars) {
  for (uint8_t i = 0; i < 4; i++) {
    const int h = 6 + i * 5;
    const int bx = x + i * 8;
    const uint16_t color = (i < bars) ? UI_ACCENT : UI_LINE;
    tft.fillRect(bx, y + (24 - h), 6, h, color);
  }
}

const char* trendLabel(foxhunt::Trend t) {
  switch (t) {
    case foxhunt::Trend::Warmer: return "WARMER  >>";
    case foxhunt::Trend::Colder: return "<<  COLDER";
    case foxhunt::Trend::Same: return "HOLDING";
    default: return "SEARCHING";
  }
}

void drawScreen(uint32_t now) {
  featureClearContent(FEATURE_BG);
  tft.setTextSize(1);

  char mac[20];
  snprintf(mac, sizeof(mac), "%02X:%02X:%02X:%02X:%02X:%02X",
           s_target[0], s_target[1], s_target[2],
           s_target[3], s_target[4], s_target[5]);

  tft.setTextColor(UI_FG, FEATURE_BG);
  tft.setCursor(kLeft, kBodyTop);
  tft.print("TARGET");
  tft.setTextColor(UI_ACCENT, FEATURE_BG);
  tft.setCursor(kLeft, kBodyTop + 12);
  tft.print(mac);

  const bool stale = s_lastSeenMs == 0 ||
                     foxhunt::targetIsStale(now, s_lastSeenMs, foxhunt::kDefaultStaleMs);

  /* Big signal readout. -- when nothing has been heard yet, so an empty
   * screen is never mistaken for a weak signal. */
  tft.setTextColor(UI_FG, FEATURE_BG);
  tft.setCursor(kLeft, kBodyTop + kRowH + 16);
  tft.print("SIGNAL");
  tft.setTextSize(3);
  if (stale) {
    tft.setTextColor(UI_LINE, FEATURE_BG);
    tft.setCursor(kLeft + 4, kBodyTop + kRowH + 28);
    tft.print("--");
  } else {
    tft.setTextColor(foxhunt::isClose(s_lastRssi) ? UI_ACCENT : UI_FG, FEATURE_BG);
    tft.setCursor(kLeft + 4, kBodyTop + kRowH + 28);
    tft.printf("%d", (int)s_lastRssi);
    tft.setTextSize(1);
    tft.print(" dBm");
  }
  tft.setTextSize(1);

  drawBars(kLeft + 108, kBodyTop + kRowH + 26, foxhunt::rssiBars(s_lastRssi));

  const foxhunt::Trend trend =
      stale ? foxhunt::Trend::Cold : foxhunt::trendFrom(s_prevRssi, s_lastRssi);
  tft.setTextColor(trend == foxhunt::Trend::Warmer ? UI_ACCENT
                   : trend == foxhunt::Trend::Colder ? UI_WARN
                                                     : UI_TEXT,
                   FEATURE_BG);
  tft.setCursor(kLeft, kBodyTop + kRowH * 3 + 4);
  tft.print(trendLabel(trend));

  tft.setTextColor(UI_TEXT, FEATURE_BG);
  tft.setCursor(kLeft, kBodyTop + kRowH * 3 + 22);
  tft.printf("ch %-3u  hits %lu", (unsigned)s_channel, (unsigned long)s_hits);
  tft.setCursor(kLeft, kBodyTop + kRowH * 3 + 36);
  if (s_bestRssi > -127) {
    tft.printf("best %d dBm", (int)s_bestRssi);
  } else {
    tft.print("best --");
  }

  if (foxhunt::isClose(s_lastRssi) && !stale) {
    tft.setTextColor(UI_ACCENT, FEATURE_BG);
    tft.setCursor(kLeft, kBodyTop + kRowH * 3 + 52);
    tft.print("VERY CLOSE");
  }
}

void stopRadio() {
  s_armed = false;
  esp_wifi_set_promiscuous(false);
  esp_wifi_set_promiscuous_rx_cb(nullptr);
}

}  // namespace

void setup() {
  pauseBackgroundRadioTasks();
  setTouchButtonInputEnabled(true);

  s_haveTarget = false;
  s_lastRssi = 0;
  s_lastSeenMs = 0;
  s_hits = 0;
  s_prevRssi = 0;
  s_bestRssi = -127;
  s_channel = 1;
  s_lastHopMs = 0;
  s_lastDrawMs = 0;
  s_finished = false;

  featureClearContent(FEATURE_BG);
  drawStatusBar(readBatteryVoltage(), true);

  tft.setTextSize(1);
  tft.setTextColor(UI_FG, FEATURE_BG);
  tft.setCursor(kLeft, kBodyTop + 40);
  tft.print("Enter target MAC");
  tft.setTextColor(UI_TEXT, FEATURE_BG);
  tft.setCursor(kLeft, kBodyTop + 58);
  tft.print("from WiFi Scanner");

  /* Default to the strongest AP from the most recent scan, which is almost
   * always the thing being hunted. One SELECT starts the hunt immediately;
   * the user never has to type six octets on a touch keyboard. */
  int best = -1;
  const int n = WiFi.scanComplete();
  if (n > 0) {
    int bestRssi = -128;
    for (int i = 0; i < n; i++) {
      if (WiFi.RSSI(i) > bestRssi) {
        bestRssi = WiFi.RSSI(i);
        best = i;
      }
    }
  }
  if (best < 0) {
    const int found = WiFi.scanNetworks();
    if (found > 0) best = 0;
  }
  if (best >= 0) {
    const uint8_t* bssid = WiFi.BSSID(best);
    if (bssid) {
      memcpy(s_target, bssid, foxhunt::kMacSize);
      s_haveTarget = true;
    }
  }
  WiFi.scanDelete();

  if (s_haveTarget) {
    char mac[20];
    snprintf(mac, sizeof(mac), "%02X:%02X:%02X:%02X:%02X:%02X",
             s_target[0], s_target[1], s_target[2],
             s_target[3], s_target[4], s_target[5]);
    tft.setTextColor(UI_ACCENT, FEATURE_BG);
    tft.setCursor(kLeft, kBodyTop + 90);
    tft.print("Locked:");
    tft.setCursor(kLeft, kBodyTop + 106);
    tft.print(mac);
    tft.setTextColor(UI_TEXT, FEATURE_BG);
    tft.setCursor(kLeft, kBodyTop + 132);
    tft.print("[SELECT] to start");
  } else {
    tft.setTextColor(UI_WARN, FEATURE_BG);
    tft.setCursor(kLeft, kBodyTop + 90);
    tft.print("No networks found");
    tft.setCursor(kLeft, kBodyTop + 106);
    tft.print("[SELECT] to retry");
  }
}

void loop() {
  /* Wait for SELECT before touching the radio, so the setup screen is
   * readable rather than instantly replaced. */
  if (!s_armed && !s_finished) {
    if (isButtonPressedEdge(BTN_SELECT)) {
      if (!s_haveTarget) {
        setup();          /* retry the scan */
        return;
      }
      WiFi.mode(WIFI_STA);
      WiFi.disconnect();
      esp_wifi_set_channel(s_channel, WIFI_SECOND_CHAN_NONE);
      esp_wifi_set_promiscuous_rx_cb(&huntSniffer);
      esp_wifi_set_promiscuous(true);
      s_armed = true;
      s_lastHopMs = millis();
    }
  }

  if (s_armed) {
    const uint32_t now = millis();

    /* Hop channels. An ESP32 radio hears one channel at a time, so without
     * this the target is invisible whenever it is not on the current one. */
    if (now - s_lastHopMs >= kHopIntervalMs) {
      s_lastHopMs = now;
      s_channel = foxhunt::nextChannel(s_channel, 13);
      esp_wifi_set_channel(s_channel, WIFI_SECOND_CHAN_NONE);
    }

    if (s_lastSeenMs != 0) {
      if (s_bestRssi == -127 || s_lastRssi > s_bestRssi) {
        s_bestRssi = s_lastRssi;
      }
    }

    if (now - s_lastDrawMs >= kDrawIntervalMs) {
      s_lastDrawMs = now;
      drawScreen(now);
      s_prevRssi = s_lastRssi;
    }
  }

  if (featureExitButtonPressed()) {
    stopRadio();
    s_finished = true;
    feature_exit_requested = true;
  }
}

}  // namespace FoxHunt
