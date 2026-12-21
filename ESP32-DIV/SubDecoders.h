#pragma once
#include <Arduino.h>

// Experimental receive-only CC1101 FIFO decoders. Packet layouts are generic
// placeholders and have not been verified against commercial sensors.
namespace SubDecoders {
enum Kind { TPMS, WEATHER, METER, SENSORS, RELAY };
void setup(Kind k);
void loop();
void exit();
}
