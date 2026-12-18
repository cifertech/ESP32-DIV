# V2 validation checklist

The default board profile on this branch is **ESP32-DIV V2 / ESP32‑S3**
(`BoardConfig.h`), but nothing here has been compiled for the device or run
on hardware. This document is the list of things that are *known unknown*
and must be checked before any firmware from this branch is flashed.

> **There is no verified flashable image on this branch.** Everything below
> is a checklist for producing one, not a record of one existing.

## 1. Toolchain and libraries

| Item | Upstream expectation | State here |
| --- | --- | --- |
| Arduino ESP32 core | 2.0.10 | not installed; build not attempted |
| TFT_eSPI | customized `User_Setup` matching V2 wiring | present in `Libraries/`, unverified |
| XPT2046_Touchscreen | customized | present, unverified |
| NimBLE-Arduino | version per `Libraries/` | present, unverified |
| RCSwitch / IRremote / MFRC522 / TinyGPS++ | per `Libraries/` | present, unverified |

A previously considered PlatformIO package used a *different* core version,
so it is not a substitute for the upstream core 2.0.10 setup.

## 2. Board profile and wiring

- [ ] Confirm `BOARD_ESP32_DIV_V2` is the profile matching the physical board.
- [ ] Confirm display driver, rotation and pin map in `config.h`/`shared.h`
      against the schematic in `Schematic/`.
- [ ] Confirm touch controller pins and `TOUCH_ROTATION`.
- [ ] Confirm button/encoder wiring (`HAS_PCF8574_BUTTONS`).
- [ ] Confirm SD card pins and card-detect (`SD_CD`).

## 3. Touch and settings

- [ ] Run **Touch Calibrate** and verify all four targets register on a
      *fresh* press (the new code rejects held touches and out-of-range
      samples).
- [ ] Confirm the saved `settings.json` passes
      `python3 tools/check_touch_settings.py settings.json`.
- [ ] Verify `tools/check_touch_settings.py` output matches what the device
      wrote.
- [ ] Verify invalid/edited calibration falls back to board defaults on boot
      instead of producing an unusable touch screen.
- [ ] Confirm the preview's `N/A` battery matches the real status bar on V2.

## 4. Battery

`shared.h` sets `BATTERY_ADC_PIN` to `-1` for non‑V1 boards, including V2.
The firmware now skips the ADC read and shows `N/A`.

- [ ] Determine whether V2 has a battery divider at all.
- [ ] If it does: confirm the ADC pin, measure the divider, and update
      `BATTERY_ADC_PIN` / the scaling in `readBatteryVoltage()`.
      `BATTERY_VDIV_R1/R2` (200k/100k) are **not** used yet because they are
      unvalidated.
- [ ] Verify `N/A` is preferable to a wrong percentage on this hardware.

## 5. Wi-Fi and BLE radios

- [ ] Confirm active scans work and the AP list stays within capacity.
- [ ] Confirm management-frame handling does not crash on short/corrupt
      frames (the new length check is host-tested only).
- [ ] Verify deauth counters saturate rather than wrap under a flood.
- [ ] Confirm BLE manufacturer/service data renders as hex without
      truncation or crashes.
- [ ] Remember: ESP32‑S3 is **2.4 GHz Wi-Fi and BLE only**. No 5/6 GHz
      Wi-Fi, no Bluetooth Classic.

## 6. EEPROM / captive portal

- [ ] **Back up EEPROM and SD contents before testing.** The previous
      layout allowed a 20th credential record to overwrite the counter at
      address 1248; existing data from an affected device cannot be trusted.
- [ ] Use dummy credentials only. Captured credentials are still stored and
      displayed in plaintext by upstream functionality.
- [ ] Verify the credential count is normalized after flashing the new
      firmware (invalid counts reset to 0).

## 7. Recording a build

If you produce a binary:

1. Record the exact toolchain/core versions and library commit hashes.
2. Compile for the exact V2 profile with no local edits.
3. Record the binary SHA‑256.
4. Flash to a bench device first, not a primary unit.
5. Re-run the touch, settings, battery and radio checks above.

## What the host tests do and do not cover

`tests/run_all.sh` passes: 2343 C++ helper checks, 56 survey checks,
20 Python tool tests, 10 server tests, 18 LLM pipeline tests, and two
JavaScript preview checks. They also pass under AddressSanitizer and
UndefinedBehaviorSanitizer.

They exercise **pure helper logic**, parser behaviour, a mock Arduino API
and simulated models. They do **not** exercise the ESP32 radio, the display,
the touch controller, FreeRTOS task interactions, or library version
compatibility. Passing them is necessary but not sufficient for a working
device.
