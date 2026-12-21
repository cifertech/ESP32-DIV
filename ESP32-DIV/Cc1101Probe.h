#pragma once
#include <Arduino.h>
#include <SPI.h>

// Safe, bounded CC1101 SPI presence check.
// ELECHOUSE_CC1101::Init() and SpiReadStatus() spin forever on
// `while (digitalRead(MISO_PIN))` when no CC1101 is attached or MISO floats
// HIGH, which trips the Task WDT. Call this after reclaimSharedSpiBus().
static inline bool cc1101ReadStatusBounded(uint8_t addr, uint8_t& out) {
  digitalWrite(CC1101_CS, LOW);
  const uint32_t t0 = micros();
  bool ready = false;
  while ((uint32_t)(micros() - t0) < 10000u) {
    if (digitalRead(CC1101_MISO) == LOW) {
      ready = true;
      break;
    }
  }
  if (!ready) {
    digitalWrite(CC1101_CS, HIGH);
    return false;
  }
  SPI.transfer(static_cast<uint8_t>(addr | 0xC0u));  // READ_BURST for status regs
  out = SPI.transfer(0x00);
  digitalWrite(CC1101_CS, HIGH);
  return true;
}

static inline bool cc1101ProbeOnce() {
  uint8_t part = 0xFF;
  uint8_t ver = 0xFF;
  if (!cc1101ReadStatusBounded(0x30, part)) return false;  // PARTNUM
  delayMicroseconds(20);
  if (!cc1101ReadStatusBounded(0x31, ver)) return false;   // VERSION
  return part == 0x00 && ver != 0x00 && ver != 0xFF;
}

static inline bool cc1101Probe() {
  pinMode(CC1101_CS, OUTPUT);
  digitalWrite(CC1101_CS, HIGH);

  SPI.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0));
  bool ok = cc1101ProbeOnce();
  if (!ok) {
    // Non-blocking SRES strobe in case an attached CC1101 is in a stale state.
    digitalWrite(CC1101_CS, LOW);
    delayMicroseconds(20);
    SPI.transfer(0x30);  // CC1101_SRES
    digitalWrite(CC1101_CS, HIGH);
    SPI.endTransaction();
    delay(5);
    SPI.beginTransaction(SPISettings(4000000, MSBFIRST, SPI_MODE0));
    ok = cc1101ProbeOnce();
  }
  SPI.endTransaction();
  return ok;
}
