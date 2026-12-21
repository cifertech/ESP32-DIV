# This fork's changes

This repository is a fork of [`cifertech/ESP32-DIV`](https://github.com/cifertech/ESP32-DIV)
(MIT, © CiferTech). Everything below is what the fork adds or changes.

## 1. Defect fixes with provable causes

Thirteen distinct defects covering 24 upstream issue numbers. The full
cross-reference — issue numbers, root cause, fix, and the regression check that
guards each one — is
[`docs/ISSUE-TRIAGE.md`](https://github.com/deoviron3d/ESP32-DIV/blob/main/docs/ISSUE-TRIAGE.md).

The ones people notice:

| Symptom | Cause | Fixed by |
|---|---|---|
| Battery always shows 0% | Neither V1 nor V2 connects the ADC divider; the real gauge is an IP5306 on I2C | `FuelGauge.h`; falls back to `N/A`, never a fabricated `0%` |
| Manual WiFi scan reboots the device | `pauseBackgroundRadioTasks()` stopped the GPS wardriver but not the WiFi scanner task, so two tasks drove one radio | `bgScanPaused` guard checked before every radio call |
| Exit does not stop the jammer / deauther | Cleanup only ran on one branch of the dispatcher | `Teardown()` on every dispatch path |
| Camera-style deauth does nothing | Reason code written one byte past a 26-byte array | Reason code at the documented offset; full frame sent |
| BLE sniffer reboots after a minute | Tight scan loop starved the IDLE task (Task WDT) | Per-chunk `vTaskDelay(1)` |
| Won't build on current libraries | Four wrong pins, two API changes | `FftCompat.h`, `BleCompat.h`, corrected `libraries.json` |

**Read the honesty section before trusting any of it:** every one of these is
verified by host tests and by the compiler. None has been flashed to a board by
this fork's maintainer.

## 2. A verified build and release pipeline

Two workflows, and they are the reason you can trust the download:

- **`pages-deploy.yml`** compiles all three profiles, merges each into one
  image, checks the images are real ESP images (bootloader magic at each chip's
  real offset, application at `0x10000`, plausible size), publishes the site,
  and uploads the same bytes for release.
- **`release-firmware.yml`** takes *only* that artifact, re-verifies it, and
  publishes a GitHub release. It cannot release an image that did not pass.

If a build fails, nothing is published. If a version is already released, a
rebuild gets a `-build.<sha>` suffix instead of overwriting a download people
already have.

## 3. Tooling

| Tool | Purpose |
|---|---|
| `tools/audit_dependencies.py` | Checks every pin against the API the sketch actually calls; `--online` resolves real tags |
| `tools/check_jammer_tables.py` etc. | Parse the real firmware source and fail if a fix is reverted |
| `tools/esp32-div-flasher/` | Desktop GUI flasher; reads its download repo from `fork.json` |
| `tests/` | ~2,400 host checks, sanitizer builds, mock-library builds for both arduinoFFT and both NimBLE majors |

## 4. One place to repoint the clone

`fork.json` and `docs/fork-config.js` hold the owner/repo. Every link, API call
and download on the site and in the desktop flasher derives from them, and
`tests/js/fork_config_test.mjs` fails if the two disagree.

## What is verified, and what is not

| Verified | How |
|---|---|
| Compiles for V2, V1 and CYD | CI, core 2.0.17, 12 pinned libraries |
| Released images are structurally valid | bootloader magic, app offset, size |
| ~2,400 host checks pass | `tests/run_all.sh` |
| Bug fixes do what the tests claim | regression checks fail when a fix is reverted |

| **Not** verified | Consequence |
|---|---|
| Anything on physical hardware | radio behaviour, display, touch, battery percentage are all unmeasured |
| Upload and first boot | untested |
| Range, accuracy, timing of any radio feature | unmeasured |
| Antenna/shield assembly | out of scope for software |

72 of 143 open upstream issues are hardware, sourcing or assembly — no code
change fixes those.
