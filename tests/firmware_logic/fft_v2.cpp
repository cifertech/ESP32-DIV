// FftCompat.h must detect arduinoFFT 2.x and drive the template API.
#include "FftCompat.h"
#include <cstdio>

int main() {
#if !defined(SPECTRA_FFT_V2)
  std::printf("FAIL: arduinoFFT 2.x was not detected as V2\n");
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
  std::printf("OK: arduinoFFT 2.x path selected\n");
  return 0;
#endif
}
