<!--
NOTE: this file is the original status report supplied with the request.
The reported SPECTRA commits were not reachable from this workspace
(GitHub returned HTTP 403), so the work was recreated from this report and
the base firmware. See docs/RECREATION-NOTES.md for what was reproduced,
what differs, and what remains unverified. The status below is otherwise
unchanged.
-->

Pull request:** https://github.com/deoviron3d/SPECTRA/pull/1

**Commits:** `1cc8595` (import and touch calibration), `4df08cb` (V2 improvements and toolkit previews).

**Current status:** Experimental. The ESP32 firmware has not been compiled for the device or tested on hardware; no verified flashable firmware image was produced.

## 1. ESP32-DIV firmware brought into SPECTRA

- Imported the ESP32-DIV firmware snapshot from CiferTech upstream commit `90f7967c4dc7bcd8c09ebdcf421886737516ddc2` into `ESP32-DIV/`, retaining its license and attribution. The project keeps the creator's touchscreen UI as its baseline.

- The selected default board profile is ESP32-DIV V2 / ESP32-S3. Settings, display configuration, board wiring, libraries and attached hardware still require validation against the actual device.

- Kept the firmware inside SPECTRA rather than replacing the repository. The LLM toolkit and web dashboard are separate companion components, not firmware running on the ESP32.

## 2. Firmware changes

### Touchscreen and settings

- Added bounded coordinate mapping, including reversed-axis handling, and protection against division by zero.

- Validate saved calibration and fall back to board defaults for invalid or incompatible settings. Calibration requires fresh presses and checks 12-bit input ranges.

- Detect partial settings writes. This detection does not make the write operation atomic.

- Added a read-only settings-backup diagnostic at `tools/check_touch_settings.py` and host tests for mapping and validation.

### Wi-Fi

- Added length checks before processing management frames, including the deauthentication detector.

- Bounded several access-point lists to the board's configured capacity (50 for V2), handled null BSSIDs and allocation failures, and improved string termination and empty-list cleanup. The bounded lists retain the first results returned, not necessarily the strongest.

- Limited detector analysis to populated entries, preserved counts by BSSID across rescans, handled timer rollover and saturated counters. Shared SSIDs are described as observations, not proof of an evil-twin attack.

- These changes have host-helper tests, but real radio callbacks and behavior on hardware remain unverified.

### Bluetooth LE

- Added handling for scanner initialization failure.

- Display bounded hexadecimal prefixes for binary manufacturer and service data instead of treating arbitrary bytes as strings.

- Added host tests for the BLE display helper; this is not a full BLE stack or radio test.

### Storage and battery status

- Corrected an EEPROM layout overlap by limiting captive-portal records to 19 and normalizing invalid counts. A previous 20th record overlapped the counter and cannot be trusted; back up EEPROM before testing.

- Added bounds and termination checks for stored strings and removed some plaintext serial logging. **Captured credentials can still be stored and displayed in plaintext** by upstream functionality. Do not use real credentials during testing.

- When a battery ADC pin is not configured, avoid reading an invalid pin and show `N/A` rather than a misleading percentage. V2 battery wiring and divider values remain unverified.

## 3. Companion tools

- `tools/SpectraSurvey/`: separate serial Wi-Fi survey sketch, idle until requested, with host-tested scheduling and mock Arduino compilation. It has not been built with the ESP32 toolchain or tested on a device.

- `tools/inspect_wifi_pcap.py`: offline, read-only classic-PCAP frame counter for 802.11/radiotap captures. Reports frame categories without printing network identifiers or payloads. Counts do not prove an attack. Upstream capture timestamps may reflect uptime rather than wall-clock time.

- `tools/check_touch_settings.py`: checks a copied settings JSON file without modifying it.

- Test files under `tests/` exercise isolated helpers, mocked survey behavior, settings diagnostics and synthetic packet captures.

## 4. LLM red-team integration and dashboard

- Added a separately licensed adaptation of `volt-l18/llm-redteam-pipeline` at `integrations/llm-redteam/`, based on upstream commit `52d3506c6c15755f5503a4f895b8e34d31a1427f`.

- Added an offline CLI dry run with simulated attacker, target and evaluator; improved prompt paths, dependency injection, rubric forwarding, reporting safeguards and CLI tests. Simulated logs are labeled and excluded from real breach statistics.

- Added the separate `web/` dashboard to inspect imported logs and invoke the offline dry run through a bounded HTTP endpoint. Imported log files are processed in browser memory; the simulation endpoint temporarily writes output and deletes it afterward.

- A real provider/model call was not verified. Arena API credentials were not available, and no Arena model execution occurred. No credentials are included in the repository. See `integrations/llm-redteam/INTEGRATION.md`.

## 5. Device startup preview

- Added `web/device/`, an interactive browser-only visual approximation of the boot animation and menu, using monochrome artwork extracted from the included firmware. It is not an emulator: it does not run ESP32 code, use hardware or transmit radio signals. Menu screens, enclosure, colors and timing may differ from a real device.

- Added the self-contained `web/device-preview.html` so it can be downloaded and opened locally without the sandbox preview URL. The original direct sandbox link required a traffic access token, which was not exposed to the session.

## 6. Documentation, research and project presentation

- Expanded `README.md` with build guidance, tool descriptions, status and limitations.

- Added `docs/V2-VALIDATION.md`, `docs/RESEARCH.md` and `docs/COMPETITION-WIRELESS.md`, covering V2 validation, source review, related tools, radio capabilities and legal considerations.

- Added a GitHub bug-report template and expanded the host-test workflow in `.github/`.

- Research distinguished ESP32-S3's 2.4 GHz Wi-Fi and BLE from unsupported 5/6 GHz Wi-Fi and Bluetooth Classic. Some upstream features require external shield modules. Feature names are not evidence of verified operation.

- Radio transmission and interference must comply with law and authorization; permission or shielding alone does not establish a legal exception for jamming.

## 7. Tests and build status

- Most recent pre-push checks passed for host C++ touch, Wi-Fi, BLE-display, battery, storage and survey helpers, including a mocked survey sketch build. Seven Python settings/PCAP tests and five LLM integration tests passed. Preview JavaScript syntax checks passed. These are host-side checks, not ESP32 firmware or radio validation.

- Earlier helper checks were also run with address and undefined-behavior sanitizers. Passing isolated tests does not guarantee overall firmware correctness.

- An embedded build was attempted, but access to required compiler/framework package hosts was unavailable. The upstream project specifies Arduino ESP32 core 2.0.10 and customized libraries; a previously considered PlatformIO package used a different core version. No working ESP32 binary or hardware validation was produced.

- Before flashing: back up firmware, EEPROM and SD data; obtain matching upstream libraries and toolchain; compile for the exact V2 configuration; record the binary hash; and perform staged hardware validation. See `docs/V2-VALIDATION.md`.

## 8. GitHub actions and fork attempt

- Created the existing pull request linked above and pushed the two listed commits to this session's branch. The PR includes the imported firmware and subsequent improvements.

- A request to fork `cifertech/ESP32-DIV` into `deoviron3d` failed with GitHub HTTP 403 (`Resource not accessible by integration`). No fork was created by this session.

- This report was created after the listed commits; it is a workspace file and is not included in the PR unless subsequently committed and pushed.

## Where to look next

- Project overview and commands: `README.md`

- V2 checklist and limitations: `docs/V2-VALIDATION.md`

- Research and risk notes: `docs/RESEARCH.md`, `docs/COMPETITION-WIRELESS.md`

- ESP32 firmware: `ESP32-DIV/`

- Offline device preview: `web/device-preview.html`

- LLM integration setup: `integrations/llm-redteam/INTEGRATION.md`

- Full exact change list: `git diff --stat 359139f4162bde337f8e6501bf93fa20541fd401..4df08cb` and `git diff 359139f4162bde337f8e6501bf93fa20541fd401..4df08cb`

---

## Fork ownership — completed 2026-12-13

Everything the site and tools do now runs from `deoviron3d/ESP32-DIV`.

- **Identity** lives in `fork.json` (Python, tests) and `docs/fork-config.js`
  (browser). A test fails if the two disagree.
- **Site**: 14 repository links and 8 wiki links resolve to this fork, each with
  a static fallback. One footer link attributes the original project; a test
  asserts that this is the only upstream URL on the page.
- **Downloads**: `flash_div.py` reads its repository from `fork.json`. The
  committed upstream binaries were deleted; nothing in git is flashable.
- **Releases**: `release-firmware.yml` publishes the images the deploy builds,
  re-verifying them first. Verified live — `v1.7.2` and `v1.7.2-build.66a0f87`,
  three assets each, and the desktop flasher resolves them.
- **Wiki**: 8 pages are written in `wiki/`. **Publishing is the one step that
  cannot be automated**: GitHub creates `<repo>.wiki.git` on the first page
  saved in the web UI and exposes no API for it. Create one page at
  https://github.com/deoviron3d/ESP32-DIV/wiki, then run:

      ./tools/publish_wiki.sh

  The script checks first and prints these instructions instead of failing.

Still true: no hardware has run this firmware. Version labels and release notes
say so.
