#pragma once
// JammerChannels.h — pure, host-testable 2.4 GHz channel tables for the
// nRF24 jammer modes.
//
// The nRF24L01 RF_CH register sets the centre frequency to 2400 + n MHz, so
// every entry must be a legal RF channel in [0, 125]. Issue #259: the WiFi and
// Zigbee tables held the *protocol's* channel numbers (WiFi 1..12, Zigbee
// 11/15/20/25), which land at 2401..2412 MHz and 2411..2425 MHz — the bottom
// edge of the band only. The Bluetooth table also carried 0 and 1, which are
// below the 2402 MHz Bluetooth band start.
//
// No Arduino dependencies so the host test suite can compile this directly.

#include <stdint.h>

static constexpr uint8_t NRF24_MIN_RF_CH = 0;
static constexpr uint8_t NRF24_MAX_RF_CH = 125;

// 2400 + n MHz -> 2402..2480 MHz is RF_CH 2..80.
static constexpr uint8_t BT_MIN_RF_CH = 2;
static constexpr uint8_t BT_MAX_RF_CH = 80;

static constexpr uint8_t WIFI_CH_COUNT = 13;
static constexpr uint8_t ZIGBEE_CH_COUNT = 16;

// 802.11 channel k is centred on 2412 + 5(k-1) MHz -> RF_CH 12 + 5(k-1).
// k = 1..13 maps to RF_CH 12, 17, ..., 72.
static inline int wifiChannelToRfCh(int wifiChannel) {
  if (wifiChannel < 1 || wifiChannel > 13) return -1;
  return 12 + 5 * (wifiChannel - 1);
}

// 802.15.4 channel k is centred on 2405 + 5(k-11) MHz -> RF_CH 5 + 5(k-11).
// k = 11..26 maps to RF_CH 5, 10, ..., 80.
static inline int zigbeeChannelToRfCh(int zigbeeChannel) {
  if (zigbeeChannel < 11 || zigbeeChannel > 26) return -1;
  return 5 + 5 * (zigbeeChannel - 11);
}

// Legal RF channel check, used to reject entries that would be ignored or
// silently masked by the radio.
static inline bool rfChValid(int rfCh) {
  return rfCh >= NRF24_MIN_RF_CH && rfCh <= NRF24_MAX_RF_CH;
}

// True when every entry of a table is a legal RF channel.
template <typename T, unsigned N>
static inline bool rfChTableValid(const T (&table)[N]) {
  for (unsigned i = 0; i < N; ++i) {
    if (!rfChValid((int)table[i])) return false;
  }
  return true;
}
