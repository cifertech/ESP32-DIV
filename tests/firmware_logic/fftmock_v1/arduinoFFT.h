// TEST DOUBLE — not the real library.
// Minimal stand-in for arduinoFFT 1.x (plain class, PascalCase methods), used
// by tests/firmware_logic/fft_v1.cpp to prove FftCompat.h detects 1.x.
#pragma once
#include <cstdint>
#define FFT_FORWARD 0
#define FFT_WIN_TYP_HAMMING 0
class arduinoFFT {
 public:
  void Windowing(double*, uint16_t, uint8_t, uint8_t) {}
  void Compute(double*, double*, uint16_t, uint8_t) {}
  void ComplexToMagnitude(double*, double*, uint16_t) {}
};
