#include "NeoPixel.h"

#include "SettingsStore.h"

#if defined(BOARD_ESP32_DIV_V2)
#include <Adafruit_NeoPixel.h>

namespace {
Adafruit_NeoPixel pixels(NEOPIXEL_COUNT, NEOPIXEL_PIN, NEO_GRB + NEO_KHZ800);
bool initialized = false;
uint16_t rainbowHue = 0;
uint32_t lastRainbowUpdate = 0;

uint32_t currentRainbowColor(uint16_t pixel) {
  const uint16_t hue = (uint16_t)(rainbowHue + (uint32_t)pixel * 65536UL / NEOPIXEL_COUNT);
  return pixels.gamma32(pixels.ColorHSV(hue));
}
}
#endif

void beginNeoPixel() {
#if defined(BOARD_ESP32_DIV_V2)
  pixels.begin();
  initialized = true;
  refreshNeoPixel();
#endif
}

void refreshNeoPixel() {
#if defined(BOARD_ESP32_DIV_V2)
  if (!initialized) return;

  const auto& s = settings();
  const uint8_t brightness = (uint16_t)NEOPIXEL_BRIGHT_MAX * s.neopixelBrightness / 10;
  pixels.setBrightness(brightness);

  for (uint16_t i = 0; i < NEOPIXEL_COUNT; ++i) {
    uint32_t color = 0;
    if (s.neopixelEnabled) {
      if (s.neopixelColor == NEOPIXEL_RAINBOW_MODE) {
        color = currentRainbowColor(i);
      } else {
        const uint16_t color565 = accentColor565(s.neopixelColor);
        const uint8_t red = (color565 >> 8) & 0xF8;
        const uint8_t green = (color565 >> 3) & 0xFC;
        const uint8_t blue = (color565 << 3) & 0xF8;
        color = pixels.Color(red, green, blue);
      }
    }
    pixels.setPixelColor(i, color);
  }
  pixels.show();
#endif
}

void updateNeoPixelAnimation() {
#if defined(BOARD_ESP32_DIV_V2)
  if (!initialized) return;
  const auto& s = settings();
  if (!s.neopixelEnabled || s.neopixelColor != NEOPIXEL_RAINBOW_MODE) return;

  const uint32_t now = millis();
  if (now - lastRainbowUpdate < 30) return;
  lastRainbowUpdate = now;
  rainbowHue += 256;

  const uint8_t brightness = (uint16_t)NEOPIXEL_BRIGHT_MAX * s.neopixelBrightness / 10;
  pixels.setBrightness(brightness);
  for (uint16_t i = 0; i < NEOPIXEL_COUNT; ++i) {
    pixels.setPixelColor(i, currentRainbowColor(i));
  }
  pixels.show();
#endif
}
