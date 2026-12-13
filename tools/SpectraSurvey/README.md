# SpectraSurvey

A separate, minimal serial Wi-Fi survey sketch. It is **not** part of the
main ESP32-DIV firmware and shares no state with it.

## Why a separate sketch

The main firmware owns the display, touchscreen, SD card and radio modes.
A diagnostic sketch that fights for those resources is hard to trust, so
this one:

- prints plain text over serial and touches no peripheral but the radio;
- is **idle on boot** — it performs no scan and transmits nothing until the
  operator types `start`;
- uses passive scans only (no probe requests, no deauth, no injection);
- uses a fixed-size channel histogram and saturating counters.

All timing decisions live in `SurveyScheduler.h`, which is pure C++ and
host-tested. The sketch is a thin shell around it.

## Status

| Item | State |
| --- | --- |
| Scheduler logic | host-tested (56 checks, `run_tests.sh`) |
| Sketch compiles against mock Arduino API | yes (`test_survey.cpp` includes the real `.ino`) |
| Built with the ESP32 toolchain | **no** |
| Tested on a device | **no** |
| Radio behaviour verified | **no** |

## Commands (serial, 115200 baud)

| Command | Effect |
| --- | --- |
| `start` | begin surveying (passive scans) |
| `stop` | stop; counters stay until the next `start` |
| `status` | print phase, scan/frame/report counters, channel histogram |
| `interval <ms>` | scan interval, clamped to ≥ 50 ms |
| `help` | command list |

Auto-report every 10 s while active. Run limit is unset by default; set it
with `setRunLimitMs()` if you want an unattended cap.

## Host tests

```bash
tools/SpectraSurvey/run_tests.sh
```

This compiles `test_survey.cpp`, which:

1. exercises `SurveyScheduler` with a fake clock (idle behaviour, scan
   interval floor, report cadence, stop/restart, channel clamping, counter
   saturation, millis() wrap), and
2. `#include`s `SpectraSurvey.ino` against `arduino_mock/` to prove the
   sketch still compiles and to drive `setup()`/`loop()` through a start →
   scan → status → stop sequence.

The mock is a test shim, not an emulator. Passing tests do not mean the
radio works.

## Flashing

Not validated. The upstream project targets Arduino ESP32 core 2.0.10. If
you build it, use a passive-scan-only configuration and keep the sketch
idle until you explicitly start it.
