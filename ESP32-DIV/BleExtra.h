#pragma once
#include <Arduino.h>

namespace BleExtra {
void gattSetup();    void gattLoop();    void gattExit();
void fuzzSetup();    void fuzzLoop();    void fuzzExit();
void trackerSetup(); void trackerLoop(); void trackerExit();
void cameraSetup();  void cameraLoop();  void cameraExit();
void flockSetup();   void flockLoop();   void flockExit();
void pwnSetup();     void pwnLoop();     void pwnExit();
}
