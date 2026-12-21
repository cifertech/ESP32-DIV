#!/usr/bin/env python3
"""Extract battery and status-bar logic from ESP32-DIV/utils.cpp and verify
it against the pure Battery.h helpers.

The extraction means the test tracks the real firmware source: if the
sentinel handling for an unconfigured battery ADC pin regresses, this fails.

Run: python3 tests/firmware_logic/extract_test.py
"""

from __future__ import annotations

import subprocess
import sys
import tempfile
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent.parent
UTILS = REPO / "ESP32-DIV" / "utils.cpp"

MAIN = r'''
int main(){
  // readBatteryVoltage() must not touch the ADC on an unconfigured pin.
  float v = readBatteryVoltage();
  if (v != kBatteryVoltageUnknown) return 1;

  // Sentinel transitions must force a status-bar repaint.
  if (!statusBarBatteryMeaningfulChange(-1, -2, false)) return 2;  // first draw
  if (!statusBarBatteryMeaningfulChange(50, -1, false)) return 3;  // N/A -> %
  if (!statusBarBatteryMeaningfulChange(-1, 50, false)) return 4;  // % -> N/A
  if (statusBarBatteryMeaningfulChange(-1, -1, false)) return 5;   // unchanged
  if (statusBarBatteryMeaningfulChange(50, 51, false)) return 6;   // <3 within band
  if (!statusBarBatteryMeaningfulChange(53, 50, false)) return 7;  // >=3 change
  return 0;
}
'''

HEADER = r'''
#include <cmath>
#include "TouchMap.h"
#include "Battery.h"

enum { ADC_11db = 0 };
#define BATTERY_ADC_PIN -1
static inline int analogSetPinAttenuation(int,int){return 0;}
static inline int analogReadMilliVolts(int){return 0;}
static inline void delayMicroseconds(unsigned){}
'''


def extract() -> str:
    src = UTILS.read_text(encoding="utf-8")
    i = src.index("float readBatteryVoltage()")
    j = src.index("float readInternalTemperature()", i)
    batt = src[i:j]

    i = src.index("static bool statusBarBatteryMeaningfulChange")
    j = src.index("static int statusBarTempBand", i)
    meaning = src[i:j]
    return batt + "\n" + meaning


def main() -> int:
    source = HEADER + extract() + MAIN
    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "battery_extract.cpp"
        path.write_text(source, encoding="utf-8")
        binary = Path(tmp) / "battery_extract"
        proc = subprocess.run(
            [
                "g++", "-std=c++17", "-Wall", "-Wextra", "-Werror",
                f"-I{REPO / 'ESP32-DIV'}",
                str(path), "-o", str(binary),
            ],
            capture_output=True,
            text=True,
        )
        if proc.returncode != 0:
            print("FAIL: extracted battery code did not compile:", file=sys.stderr)
            print(proc.stderr[:4000], file=sys.stderr)
            return 1
        run = subprocess.run([str(binary)], capture_output=True, text=True)
        if run.returncode != 0:
            print(f"FAIL: battery behaviour check returned {run.returncode}",
                  file=sys.stderr)
            return 1

    print("Battery sentinel and status-bar change detection: all checks passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
