#include "NeoPixel.h"

#include "SettingsStore.h"

#if defined(BOARD_ESP32_DIV_V2)
#include <Adafruit_NeoPixel.h>

namespace {
Adafruit_NeoPixel pixels(NEOPIXEL_COUNT, NEOPIXEL_PIN, NEO_GRB + NEO_KHZ800);
bool initialized = false;
uint8_t rainbowStep = 0;
uint32_t lastRainbowUpdate = 0;
uint8_t lastColorMode = 0xFF;

uint32_t currentRainbowColor() {
  static const uint8_t colors[][3] = {
    {255, 0, 0},     // Red
    {255, 127, 0},   // Orange
    {255, 255, 0},   // Yellow
    {0, 255, 0},     // Green
    {0, 0, 255},     // Blue
    {75, 0, 130},    // Indigo
    {148, 0, 211},   // Violet
  };
  const uint8_t* color = colors[rainbowStep];
  return pixels.Color(color[0], color[1], color[2]);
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
  if (s.neopixelColor == NEOPIXEL_RAINBOW_MODE && lastColorMode != NEOPIXEL_RAINBOW_MODE) {
    rainbowStep = 0;
    lastRainbowUpdate = millis();
  }
  lastColorMode = s.neopixelColor;
  const uint8_t brightness = (uint16_t)NEOPIXEL_BRIGHT_MAX * s.neopixelBrightness / 10;
  pixels.setBrightness(brightness);

  for (uint16_t i = 0; i < NEOPIXEL_COUNT; ++i) {
    uint32_t color = 0;
    if (s.neopixelEnabled) {
      if (s.neopixelColor == NEOPIXEL_RAINBOW_MODE) {
        color = currentRainbowColor();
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
  if (now - lastRainbowUpdate < 500) return;
  lastRainbowUpdate = now;
  rainbowStep = (rainbowStep + 1) % 7;

  const uint8_t brightness = (uint16_t)NEOPIXEL_BRIGHT_MAX * s.neopixelBrightness / 10;
  pixels.setBrightness(brightness);
  for (uint16_t i = 0; i < NEOPIXEL_COUNT; ++i) {
    pixels.setPixelColor(i, currentRainbowColor());
  }
  pixels.show();
#endif
}
