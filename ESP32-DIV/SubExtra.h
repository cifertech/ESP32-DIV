#pragma once
#include <Arduino.h>

namespace SubExtra {
void teslaSetup();    void teslaLoop();    void teslaExit();
void doorbellSetup(); void doorbellLoop(); void doorbellExit();
void garageSetup();   void garageLoop();   void garageExit();
}
