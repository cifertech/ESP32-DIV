// FftCompat.h must detect arduinoFFT 1.x and drive the legacy API.
#include "FftCompat.h"
#include <cmath>
#include <cstdio>

int main() {
#if !defined(SPECTRA_FFT_V1)
  std::printf("FAIL: arduinoFFT 1.x was not detected as V1\n");
  return 1;
#else
  double real[8] = {1, 2, 3, 4, 3, 2, 1, 0};
  double imag[8] = {9, 9, 9, 9, 9, 9, 9, 9};
  spectra_fft::spectraFftMagnitude(real, imag, 8);
  for (double v : imag) {
    if (v != 0.0) {
      std::printf("FAIL: imaginary buffer was not zeroed\n");
      return 1;
    }
  }
  std::printf("OK: arduinoFFT 1.x path selected\n");
  return 0;
#endif
}
