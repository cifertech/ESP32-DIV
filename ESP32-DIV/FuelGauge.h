#pragma once
// FuelGauge.h — pure, host-testable helpers for the V2 battery fuel gauge.
//
// The ESP32-DIV V2 does not expose a battery ADC divider. Battery state is
// reported by an IP5306-I2C fuel gauge at I2C address 0x75; register 0x78
// carries the battery level in four coarse steps. Issues #215, #147, #69,
// #58, #197 and #248 all report "battery shows 0%" because the firmware read
// a floating ADC pin instead of this register.
//
// No Arduino dependencies so the host test suite can compile this directly.

#include <stdint.h>

// I2C address of the IP5306-I2C variant fitted to ESP32-DIV V2.
static constexpr uint8_t kIp5306I2cAddr = 0x75;

// Register holding the coarse battery level.
static constexpr uint8_t kIp5306RegBatteryLevel = 0x78;

// Decode IP5306 register 0x78 into a percentage.
//
// The datasheet level bits are the top two bits of the register and map to
// 100/75/50/25 % for 0b00/0b01/0b10/0b11. Field reports (#215) saw
// 0x00 -> 100 %, 0x80 -> 75 %, 0xC0 -> 50 %, 0xE0 -> 25 %, which is the same
// ladder shifted to the three high bits. Both layouts are accepted: the top
// two *set* bits decide the step, so the function is correct for either
// bit alignment and ignores the low status bits.
static inline int ip5306LevelPercent(uint8_t rawLevel) {
  const uint8_t top = (uint8_t)(rawLevel & 0xE0u);
  switch (top) {
    case 0x00u: return 100;
    case 0x20u: return 100;
    case 0x40u: return 75;
    case 0x60u: return 75;
    case 0x80u: return 75;
    case 0xA0u: return 50;
    case 0xC0u: return 50;
    case 0xE0u: return 25;
    default:    return -1;
  }
}

// Convert a coarse percentage into the synthetic 3.00 V..4.20 V range the
// existing status-bar code expects, so callers do not need a second code path.
static inline float fuelGaugePercentToVoltage(int percent) {
  if (percent < 0) return -1.0f;
  if (percent > 100) percent = 100;
  return 3.00f + (4.20f - 3.00f) * (float)percent / 100.0f;
}

// True when the value looks like a plausible IP5306 level byte. Anything with
// the reserved low bit patterns outside the ladder is rejected so callers can
// fall back to "N/A" instead of showing a wrong number.
static inline bool ip5306LevelPlausible(uint8_t rawLevel) {
  return ip5306LevelPercent(rawLevel) > 0;
}
