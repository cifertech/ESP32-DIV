/* I2C bus pin resolution for the PCF8574 button expander.
 *
 * The problem this solves: `Wire.begin()` with no arguments uses the core's
 * default I2C pins. The expander address is auto-detected (0x20-0x27), but the
 * address scan runs on whatever bus `Wire` already opened -- so an expander
 * wired to a different pin pair is invisible no matter how long the address
 * scan is. Address auto-detection cannot fix a pin problem.
 *
 * Reported against V2.1 boards, which move the expander to GPIO 8/9 while
 * other revisions use the core default. Rather than hard-code one answer, the
 * board definition names the pin pairs to try, and this decides which to try
 * and whether a probe result is good enough to stop.
 *
 * The policy, in order:
 *   1. An explicitly configured pair (PCF8574_I2C_SDA/SCL) is used alone. If
 *      someone states the pins, scanning others would be guessing over them.
 *   2. Otherwise every candidate pair from the board definition is tried.
 *   3. The first pair that answers is kept, and the resolved pair is exposed so
 *      other I2C devices on the same bus (the fuel gauge) use it too.
 *
 * This file is pure logic so it can be host-tested; the actual Wire calls are
 * in utils.cpp, which cannot run here.
 */
#ifndef I2C_BUS_H
#define I2C_BUS_H

#include <stdint.h>

#ifndef PCF8574_MAX_CANDIDATES
#define PCF8574_MAX_CANDIDATES 4
#endif

namespace i2cbus {

struct PinPair {
  int8_t sda;   /* int8_t, not uint8_t: kUnsetPin must be representable */
  int8_t scl;
};

/* Sentinel returned when no pair has been resolved yet. -1 is not a valid GPIO
 * number, and using it as the "unset" value means a resolved pair of 0/x stays
 * distinguishable from "not resolved". */
constexpr int8_t kUnsetPin = -1;

/* Fills `out` with the candidate pairs for this board and returns how many.
 *
 * Source of the list, in order of preference:
 *   - an explicit PCF8574_I2C_SDA / PCF8574_I2C_SCL pair, if both are defined
 *   - the board's PCF8574_CANDIDATE_PINS array, if defined
 *   - the core default, expressed as {kUnsetPin, kUnsetPin}
 *
 * The last case matters: returning an empty list would mean "no bus", but a
 * board with no declared candidates should still try the default bus rather
 * than lose its buttons. */
uint8_t candidatePins(PinPair out[PCF8574_MAX_CANDIDATES]);

/* How many pairs to try. 1 when an explicit pair is configured. */
uint8_t candidateCount();

/* True when a probe result should stop the scan.
 *
 * `found` is whether any address in 0x20-0x27 answered on this pair. Once a
 * pair answers, trying further pairs risks finding a different device that
 * happens to share an address, so the scan stops at the first hit. */
bool shouldStopScan(bool found);

/* Duplicate suppression: boards often repeat the core default in their
 * candidate list. Trying the same pins twice costs a timeout each and can log
 * the same failure twice, which reads as two broken buses. */
bool samePair(const PinPair& a, const PinPair& b);

}  // namespace i2cbus

#endif  // I2C_BUS_H
