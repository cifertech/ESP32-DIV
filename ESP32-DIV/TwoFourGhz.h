#pragma once
#include <Arduino.h>

namespace TwoFourGhz {
void analyzerSetup(); void analyzerLoop(); void analyzerExit();
void multiSetup();    void multiLoop();    void multiExit();
void droneSetup();    void droneLoop();    void droneExit();
void wifiCamSetup();  void wifiCamLoop();  void wifiCamExit();
}
