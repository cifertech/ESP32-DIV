#pragma once

#include <Arduino.h>
#include "shared.h"

#ifndef SETTINGS_PATH
#define SETTINGS_PATH "/config/settings.json"
#endif

constexpr uint8_t ACCENT_PRESET_COUNT = 7;
constexpr uint8_t NEOPIXEL_RAINBOW_MODE = ACCENT_PRESET_COUNT;
constexpr uint8_t NEOPIXEL_BRIGHTNESS_DEFAULT = 5;

struct AppSettings {

  uint8_t  brightness = 100;
  Theme    theme      = Theme::Dark;
  uint8_t  accentColor = 0;

  bool     neopixelEnabled = true;
  uint8_t  neopixelColor = 0;
  uint8_t  neopixelBrightness = NEOPIXEL_BRIGHTNESS_DEFAULT;

  bool     autoWifiScan    = true;
  bool     autoBleScan     = true;

  bool     showBatteryPercent = true;

  uint16_t touchXMin = TOUCH_X_MIN;
  uint16_t touchXMax = TOUCH_X_MAX;
  uint16_t touchYMin = TOUCH_Y_MIN;
  uint16_t touchYMax = TOUCH_Y_MAX;

};

struct AccentOption {
  const char* name;
  uint16_t color565;
};

AppSettings& settings();
uint8_t accentPresetClamp(uint8_t preset);
uint16_t accentColor565(uint8_t preset);
const char* accentPresetName(uint8_t preset);

const char* settingsBoardProfileId();
void settingsApplyBoardTouchDefaults();
bool settingsLoad();
bool settingsSave();
