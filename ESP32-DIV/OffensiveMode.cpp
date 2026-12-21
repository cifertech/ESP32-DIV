#include "OffensiveMode.h"

namespace {
unsigned long s_at = 0;
bool s_on = false;
}

namespace Offensive {

bool autoArm(const char* tool) {
#if ESP32DIV_AUTOSTART_OFFENSIVE
  Serial.printf("[off] arm %s\n", tool ? tool : "unknown");
  s_at = millis();
  s_on = true;
  return true;
#else
  (void)tool;
  s_on = false;
  return false;
#endif
}

bool budgetExpired() {
#if ESP32DIV_AUTOSTART_BUDGET_MS > 0
  if (!s_on) return false;
  if ((uint32_t)(millis() - s_at) < (uint32_t)ESP32DIV_AUTOSTART_BUDGET_MS) return false;
  s_on = false;
  return true;
#else
  return false;
#endif
}

void resetBudget() {
  s_on = false;
}

}  // namespace Offensive
