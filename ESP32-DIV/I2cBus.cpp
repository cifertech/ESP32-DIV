#include "I2cBus.h"

#include "shared.h"

namespace i2cbus {

namespace {

/* Builds the candidate list once. `Wire` cannot be reconfigured cheaply and
 * the pins do not change at runtime, so there is no reason to rebuild it. */
struct Candidates {
  PinPair pairs[PCF8574_MAX_CANDIDATES];
  uint8_t count;
};

Candidates build() {
  Candidates c{};
  c.count = 0;

#if defined(PCF8574_I2C_SDA) && defined(PCF8574_I2C_SCL)
  /* Explicitly configured: that pair and nothing else. */
  c.pairs[0] = PinPair{PCF8574_I2C_SDA, PCF8574_I2C_SCL};
  c.count = 1;
#else
#if defined(PCF8574_CANDIDATE_PINS)
  /* Board definitions provide a named 2-D array (PCF8574_CANDIDATE_PINS is a
   * symbol, not a brace list), so it can be indexed as a whole. A brace list
   * cannot be converted to a pointer and cannot be subscripted. */
  const auto& pins = PCF8574_CANDIDATE_PINS;
  for (uint8_t i = 0; i < PCF8574_MAX_CANDIDATES; i++) {
    const PinPair p{static_cast<int8_t>(pins[i][0]),
                    static_cast<int8_t>(pins[i][1])};
    if (p.sda == kUnsetPin || p.scl == kUnsetPin) break;   // end of list

    bool dup = false;
    for (uint8_t j = 0; j < c.count; j++) {
      if (samePair(c.pairs[j], p)) {
        dup = true;
        break;
      }
    }
    if (dup) continue;
    c.pairs[c.count++] = p;
  }
#endif

  /* Always include the core default last, unless the list is already full.
   * Without this a board that declares candidates but has its expander on the
   * default pins would stop finding it -- a regression for every existing
   * board while fixing the new one. */
  const PinPair dflt{kUnsetPin, kUnsetPin};
  bool haveDefault = false;
  for (uint8_t j = 0; j < c.count; j++) {
    if (c.pairs[j].sda == kUnsetPin) {
      haveDefault = true;
      break;
    }
  }
  if (!haveDefault && c.count < PCF8574_MAX_CANDIDATES) {
    c.pairs[c.count++] = dflt;
  }
#endif

  return c;
}

const Candidates& list() {
  static const Candidates c = build();
  return c;
}

}  // namespace

bool samePair(const PinPair& a, const PinPair& b) {
  return a.sda == b.sda && a.scl == b.scl;
}

uint8_t candidatePins(PinPair out[PCF8574_MAX_CANDIDATES]) {
  const Candidates& c = list();
  for (uint8_t i = 0; i < c.count; i++) {
    out[i] = c.pairs[i];
  }
  return c.count;
}

uint8_t candidateCount() {
  return list().count;
}

bool shouldStopScan(bool found) {
  return found;
}

}  // namespace i2cbus
