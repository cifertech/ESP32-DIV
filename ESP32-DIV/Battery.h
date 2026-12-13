#pragma once
// Battery.h — pure, host-testable helpers for battery status. No Arduino
// dependencies so the host test suite (tests/test_battery.cpp) can compile
// this file directly.

// Sentinel returned by readBatteryVoltage() when no battery ADC pin is
// configured for the board. Callers must show "N/A" instead of a
// percentage derived from an invalid pin read.
static constexpr float kBatteryVoltageUnknown = -1.0f;

// True when a voltage reading came from a real ADC sample.
static inline bool batteryVoltageValid(float voltage) {
  return voltage >= 0.0f;
}

// Map a battery voltage onto a 0..100 percentage using the same 3.00 V..4.20 V
// window as the status bar. Returns -1 when the voltage is unknown so the
// UI can render "N/A".
static inline int batteryPercent(float voltage) {
  if (!batteryVoltageValid(voltage)) {
    return -1;
  }
  const int pct = (int)((voltage - 3.00f) / (4.20f - 3.00f) * 100.0f);
  if (pct < 0) return 0;
  if (pct > 100) return 100;
  return pct;
}
