#include "NeoPixel.h"

#include "SettingsStore.h"

#if defined(BOARD_ESP32_DIV_V2)
#include <Adafruit_NeoPixel.h>

namespace {
Adafruit_NeoPixel pixels(NEOPIXEL_COUNT, NEOPIXEL_PIN, NEO_GRB + NEO_KHZ800);
bool initialized = false;
}
#endif

void beginNeoPixel() {
#if defined(BOARD_ESP32_DIV_V2)
  pixels.begin();
  pixels.setBrightness(NEOPIXEL_BRIGHT_MAX);
  initialized = true;
  refreshNeoPixel();
#endif
}

void refreshNeoPixel() {
#if defined(BOARD_ESP32_DIV_V2)
  if (!initialized) return;

  const auto& s = settings();
  uint32_t color = 0;
  if (s.neopixelEnabled) {
    const uint16_t color565 = accentColor565(s.accentColor);
    const uint8_t red = (color565 >> 8) & 0xF8;
    const uint8_t green = (color565 >> 3) & 0xFC;
    const uint8_t blue = (color565 << 3) & 0xF8;
    color = pixels.Color(red, green, blue);
  }

  for (uint16_t i = 0; i < NEOPIXEL_COUNT; ++i) {
    pixels.setPixelColor(i, color);
  }
  pixels.show();
#endif
}
