#pragma once
#include <Arduino.h>

namespace SettingsExtra {
uint8_t screenTimeout();
void setScreenTimeout(uint8_t s);
bool ledEnabled();
void setLedEnabled(bool e);
uint8_t region();
void setRegion(uint8_t r);
void licenseScreen();
void touch();
}
