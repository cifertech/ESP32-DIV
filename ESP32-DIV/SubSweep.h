#pragma once
#include <Arduino.h>

// Passive CC1101 RSSI sweep engine behind Freq Scan, Multi-Freq, FZ Analyzer,
// RAW Rec, ProtoView, and Bug Sweeper.
namespace SubSweep {
enum Mode { FREQ_SCAN, MULTI_FREQ, FZ_ANALYZER, RAW_REC, PROTOVIEW, BUG_SWEEPER };
void setup(Mode m);
void loop();
void exit();
}
