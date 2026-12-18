// TEST DOUBLE — not the real library.
// Minimal stand-in for arduinoFFT 2.x (template class, camelCase methods, no
// legacy macros), used by tests/firmware_logic/fft_v2.cpp.
#pragma once
#include <cstdint>
namespace FFTWindow { enum Type { Hamming }; }
namespace FFTDirection { enum Type { Forward }; }
template <typename T>
class ArduinoFFT {
 public:
  ArduinoFFT(T*, T*, uint16_t, T) {}
  void windowing(FFTWindow::Type, FFTDirection::Type) {}
  void compute(FFTDirection::Type) {}
  void complexToMagnitude() {}
};
