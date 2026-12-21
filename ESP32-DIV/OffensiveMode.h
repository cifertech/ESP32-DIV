#pragma once
#include <Arduino.h>

// Default to explicit manual start (0). Define -DESP32DIV_AUTOSTART_OFFENSIVE=1
// only in a dedicated test build if immediate arming on entry is required.
#ifndef ESP32DIV_AUTOSTART_OFFENSIVE
#define ESP32DIV_AUTOSTART_OFFENSIVE 0
#endif

// Optional auto-stop budget in milliseconds (0 disables automatic cutoff).
#ifndef ESP32DIV_AUTOSTART_BUDGET_MS
#define ESP32DIV_AUTOSTART_BUDGET_MS 0UL
#endif

#ifndef ESP32DIV_RADIO_FALLBACK
#define ESP32DIV_RADIO_FALLBACK 1
#endif

namespace Offensive {
bool autoArm(const char* tool);
bool budgetExpired();
void resetBudget();
}
