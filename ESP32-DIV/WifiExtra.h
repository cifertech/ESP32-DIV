#pragma once
#include <Arduino.h>

namespace WifiExtra {
void stationSetup();    void stationLoop();    void stationExit();
void hashExportSetup(); void hashExportLoop(); void hashExportExit();
void ghostSetup();      void ghostLoop();      void ghostExit();
}
