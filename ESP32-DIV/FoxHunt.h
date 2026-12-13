/* Fox Hunt — find the physical source of a signal.
 *
 * Ported from ESP32Marauder (MIT, Copyright (c) 2020 Just Call Me Koko),
 * esp32_marauder/FoxHuntTarget.{h,cpp}. Marauder's version is four pure
 * functions with no includes beyond <stdint.h>; this keeps that shape and
 * adds the parts that need this project's radio state.
 *
 * The idea: lock onto one MAC address and walk around. The signal gets
 * stronger as you approach the transmitter. The device cannot tell you a
 * direction -- one antenna, no phase comparison -- so it shows the strength
 * and whether it is rising or falling. That is enough to do a binary search
 * by walking.
 *
 * Why this is worth having: this project sorts scans by RSSI but never tracks
 * one target over time, which is the actual "find it" workflow.
 *
 * Licence note: the four helpers below are Marauder's logic, kept under MIT
 * with the notice above. Everything else here is new for this project.
 */
#ifndef FOX_HUNT_H
#define FOX_HUNT_H

#include <stdint.h>

namespace foxhunt {

constexpr uint8_t kMacSize = 6;

/* —— Marauder's four helpers (MIT) —— */

inline bool macMatches(const uint8_t* target, const uint8_t* observed) {
  if (!target || !observed) return false;
  for (uint8_t i = 0; i < kMacSize; i++) {
    if (target[i] != observed[i]) return false;
  }
  return true;
}

inline bool shouldUpdateChannel(bool bluetooth, uint8_t channel) {
  return !bluetooth && channel > 0;
}

/* Millis-wrap safe because the subtraction is unsigned and the comparison is
 * done in the same width that wraps. */
inline bool targetIsStale(uint32_t now, uint32_t lastSeen, uint32_t timeoutMs) {
  return static_cast<uint32_t>(now - lastSeen) > timeoutMs;
}

inline uint8_t nextChannel(uint8_t current, uint8_t maximum) {
  if (maximum == 0) return 0;
  if (current == 0 || current >= maximum) return 1;
  return static_cast<uint8_t>(current + 1);
}

/* —— This project's additions —— */

/* How a reading compares with the one before it. A raw RSSI number is hard to
 * act on while walking; "warmer" is what the reader actually needs. */
enum class Trend : uint8_t { Cold, Warm, Colder, Warmer, Same };

constexpr int8_t kTrendHysteresisDb = 3;   // ignore noise-sized wobble
constexpr uint32_t kDefaultStaleMs = 5000; // target presumed gone after this

/* Compares two RSSI readings. dBm is negative, so a larger value is stronger
 * (-40 is stronger than -70). Hysteresis stops the display flickering between
 * "warmer" and "colder" when the signal is essentially unchanged. */
inline Trend trendFrom(int8_t previous, int8_t current) {
  if (previous == 0 || current == 0) return Trend::Cold;  // nothing seen yet
  const int diff = static_cast<int>(current) - static_cast<int>(previous);
  if (diff >= kTrendHysteresisDb) return Trend::Warmer;
  if (diff <= -kTrendHysteresisDb) return Trend::Colder;
  return Trend::Same;
}

/* A 0..4 bar count, the same scale the status bar already uses for Wi-Fi.
 * -30 dBm and better is full scale; -90 and worse is nothing. */
inline uint8_t rssiBars(int8_t rssi) {
  if (rssi == 0) return 0;                 // no reading
  if (rssi <= -90) return 0;
  if (rssi <= -80) return 1;
  if (rssi <= -70) return 2;
  if (rssi <= -60) return 3;
  return 4;
}

/* True when a reading is strong enough to believe the target is in the room.
 * Below this, a "hit" is more likely a distant AP reusing the MAC than the
 * device being hunted. */
inline bool isClose(int8_t rssi) { return rssi >= -55; }

/* Parses "AA:BB:CC:DD:EE:FF", "aa-bb-cc-dd-ee-ff", or bare hex. Returns false
 * and leaves out untouched on anything malformed, so a typo cannot start a
 * hunt for FF:FF:FF:FF:FF:FF. */
bool parseMac(const char* text, uint8_t out[kMacSize]);

}  // namespace foxhunt

#endif  // FOX_HUNT_H
