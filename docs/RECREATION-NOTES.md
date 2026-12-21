# Recreation notes

The original SPECTRA pull request and its two commits (`1cc8595`,
`4df08cb`) were not reachable from this workspace: the repository returned
HTTP 403 to the GitHub integration. This document records what was
recreated here from `STATUS.md` and the base firmware
(`90f7967c4dc7bcd8c09ebdcf421886737516ddc2`), and how it differs from what
the status report described.

## What was reproduced

| Area from STATUS.md | Reproduced? | Where |
| --- | --- | --- |
| Bounded touch mapping, reversed axes, div-by-zero guard | yes | `ESP32-DIV/TouchMap.h`, `Touchscreen.cpp` |
| Calibration validation + board-default fallback | yes | `SettingsStore.cpp` |
| Fresh-press requirement + 12-bit range check in calibration | yes | `utils.cpp` (`TouchCalib`) |
| Partial settings-write detection | yes | `SettingsStore.cpp` (empty file / parse failure) |
| Management-frame length checks + deauth detector | yes | `WifiHelpers.h`, `wifi.cpp` |
| AP list bounded to board capacity | yes | `wifi.cpp` (`scanNetworks`, `loadApListFromWifiCache`) |
| Saturated counters | yes | `WifiHelpers.h` (`saturatingIncrement`) |
| BLE init-failure handling | yes | `bluetooth.cpp` (3 scan paths guarded) |
| BLE binary data as bounded hex | yes | `BleDisplay.h`, `bluetooth.cpp` |
| EEPROM overlap fix (19 records) + count normalization | yes | `wifi.cpp` (`MAX_CREDS` derived from layout) |
| Reduced plaintext credential logging | yes | `wifi.cpp` (three call sites) |
| Battery `N/A` when no ADC pin | yes | `Battery.h`, `utils.cpp` (`readBatteryVoltage`, `drawStatusBar`) |
| `tools/check_touch_settings.py` | yes | read-only validator with `--self-test` |
| `tools/inspect_wifi_pcap.py` | yes | read-only pcap/radiotap summariser |
| `tools/SpectraSurvey/` | yes | idle-by-default serial sketch + host tests |
| `integrations/llm-redteam/` | yes | MIT adaptation, commit `52d3506`, offline dry run |
| `web/` dashboard + simulation endpoint | yes | stdlib server + `app.js` |
| `web/device/` + `web/device-preview.html` | yes | approximation, single-file build |
| `tests/` host suites | yes | 10 check groups, all passing |
| `docs/V2-VALIDATION.md`, `RESEARCH.md`, `COMPETITION-WIRELESS.md` | yes | |
| README section | yes | appended before the License section |
| GitHub workflow + bug-report template | yes | `.github/workflows/host-tests.yml`, issue template |

## What differs from the original report

- **Commit hashes differ.** This is a fresh recreation, not a restore of
  the original commits; there is no shared history with `1cc8595`/`4df08cb`.
- **The LLM integration is a new adaptation, not a byte-for-byte copy.**
  The upstream repo *was* reachable, so `LICENSE`, `NOTICE`, the prompt
  JSON and the module structure are grounded in the real upstream code at
  commit `52d3506c6c15755f5503a4f895b8e34d31a1427f`. The adaptation
  removes pandas/pydantic/python-dotenv from the runtime path and adds a
  dry-run mode, simulated roles and 18 offline tests.
- **Extra tests were added.** The status report mentions host tests; this
  recreation adds extraction tests that compile the *real* battery and
  EEPROM functions out of `utils.cpp`/`wifi.cpp` and run them against
  mocks. That is stronger than testing the helpers alone.
- **A genuine upstream ordering bug was found and fixed** while doing this:
  the promiscuous callback read `payload[0]` before checking `sig_len`.
- **Device preview is freshly written.** The original described
  monochrome artwork extracted from the firmware. This version reproduces
  the menu structure from `ESP32-DIV.ino` and uses CSS/SVG-free glyphs
  instead of extracting bitmap arrays, to avoid shipping generated binary
  assets that cannot be visually verified here.

## What was *not* verified

Same caveats as the original, unchanged:

- No ESP32 build. The required compiler/framework packages were not
  available, and this branch adds no binary.
- No hardware testing of touch, display, radio, SD or BLE.
- No real LLM provider call; no credentials exist in the repo.
- The "evil twin" and deauth detections remain observations, not proof of
  an attack.
- Captured credentials are still stored and displayed in plaintext by
  upstream functionality.

## Rendered previews

`docs/images/preview-frames.png` shows nine frames of the device preview
(boot spinner, logo, version, main menu with two selections, both Wi-Fi
pages, Bluetooth, and Touch Calibrate). `docs/images/dashboard.png` shows
the dashboard with a simulated and a live session imported, plus the
simulation endpoint output.

These are **static renderings**, produced by
`tools/render_preview_frames.py` (Pillow), which re-draws the same menu
data and colour tokens as `web/device/`. They are documentation images, not
screenshots of hardware. Re-render with:

```bash
pip install pillow
python3 tools/render_preview_frames.py docs/images
```

The interactive versions are the real implementation:
`python3 web/server.py --port 8000` → `/` and `/device/`.

## Reproducing the checks

```bash
./tests/run_all.sh
```

Expected summary:

```
C++ firmware helpers .................. 2343 checks, 0 failures
Touch mapping + deauth ................ all checks passed
Battery sentinel (extracted) .......... all checks passed
EEPROM layout (extracted) ............. all checks passed
SpectraSurvey scheduler ............... 56 checks, 0 failures
Python tools .......................... 20 tests OK
Dashboard server ...................... 10 tests OK
Device preview (module) ............... 12 checks, 0 failures
Device preview (single file) .......... all checks passed
LLM red-team pipeline ................. 18 tests OK
```
