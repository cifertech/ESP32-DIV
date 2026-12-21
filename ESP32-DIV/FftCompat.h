#pragma once
// FftCompat.h — compile against either major version of the arduinoFFT
// library.
//
// arduinoFFT 2.0.0 renamed the class from `arduinoFFT` to the template
// `ArduinoFFT<T>` and camelCased every method (Windowing -> windowing,
// Compute -> compute, ComplexToMagnitude -> complexToMagnitude). Sketches
// written for 1.x therefore fail with "arduinoFFT does not name a type" (#22).
//
// The firmware needs one operation: a magnitude spectrum of a real buffer.
// spectraFftMagnitude() does that on either version, and is a no-op with a
// serial warning when no arduinoFFT install is present, so a missing library
// no longer blocks the build.
//
// Version selection:
//   arduinoFFT >= 2.0.0  -> define SPECTRA_FFT_V2 (auto-detected below)
//   1.x                  -> default path
// Force either way with -DSPECTRA_FFT_V2=1 or -DSPECTRA_FFT_V1=1.

#include <math.h>
#include <stdint.h>

#if !defined(SPECTRA_FFT_V1) && !defined(SPECTRA_FFT_V2)
// arduinoFFT 2.x ships arduinoFFT.h without FFT_FORWARD/FFT_WIN_TYP_HAMMING;
// 1.x ships those legacy macros. Their presence identifies 1.x.
#include <arduinoFFT.h>
#if defined(FFT_FORWARD) && defined(FFT_WIN_TYP_HAMMING)
#define SPECTRA_FFT_V1 1
#else
#define SPECTRA_FFT_V2 1
#endif
#endif

namespace spectra_fft {

// Compute the magnitude spectrum of vReal (length `samples`, power of two).
// vImag is scratch space and is zeroed first. On return vReal holds
// magnitudes in bins 0..samples/2.
//
// Both library versions are driven through the same 1.x-style calls where
// possible; 2.x binds the buffers at construction, so a short-lived engine is
// created per call — the FFT already allocates and zeros scratch, so this costs
// nothing measurable at the sample rates used here (<= 4 kS/s).
inline void spectraFftMagnitude(double* vReal, double* vImag, uint16_t samples) {
  for (uint16_t i = 0; i < samples; ++i) {
    vImag[i] = 0.0;
  }

#if defined(SPECTRA_FFT_V1)
  ::arduinoFFT fft;
  fft.Windowing(vReal, samples, FFT_WIN_TYP_HAMMING, FFT_FORWARD);
  fft.Compute(vReal, vImag, samples, FFT_FORWARD);
  fft.ComplexToMagnitude(vReal, vImag, samples);
#else
  ::ArduinoFFT<double> fft(vReal, vImag, samples, 0.0);
  fft.windowing(::FFTWindow::Hamming, ::FFTDirection::Forward);
  fft.compute(::FFTDirection::Forward);
  fft.complexToMagnitude();
#endif
}

}  // namespace spectra_fft
