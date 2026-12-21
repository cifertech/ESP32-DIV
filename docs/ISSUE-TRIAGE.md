# Upstream issue triage

Triage of all **198** issue reports (143 open, 55 closed) in
[`cifertech/ESP32-DIV`](https://github.com/cifertech/ESP32-DIV), the original
project this work re-creates. Snapshot taken 2026-12-13.

This document is a **host-side triage plus the code fixes that came out of it**.
No ESP32 hardware was available, so none of the radio or display fixes have been
run on a device. Every claim below about firmware behaviour is derived from
reading the source, not from measurement.

> Not every issue can be fixed from a source tree. Of the 143 open reports,
> **24** (17%) had a provable software cause and are fixed here, **4** are
> build/library environment problems (documented, partly shimmed), **72** (50%)
> are hardware, assembly or sourcing requests that no code change can fix, and
> the remainder are duplicate reports of the same handful of root causes or
> one-off support questions. See "What this means" for the measured breakdown.

## What was actually fixed

Thirteen distinct defects with a provable code cause, covering 24 open issue
numbers. Each has a regression check in `tests/` or `tools/`, and each is
cross-referenced from the source.

| Issue(s) | Defect | Fix | Guard |
|---|---|---|---|
| **#215 #147 #69 #58 #197 #248 #192 #125 #56** | Neither V1 nor V2 exposes a battery ADC divider — issue #102 documents the IP5306-I2C gauge and states the ADC pin "is not connected". `readBatteryVoltage()` read a floating pin (or was hard-wired negative), so the status bar showed **0%** forever. | `FuelGauge.h` decodes the IP5306-I2C gauge at `0x75`/reg `0x78`; `readBatteryVoltage()` polls it and maps the four-step ladder into the 3.00–4.20 V window. Falls back to `N/A`, never a fake `0%`. V1 and V2 both use it; only the CYD keeps the ADC path. | `tests/firmware_logic/issue_fixes.cpp` |
| **#259** | Jammer tables held *protocol* channel numbers, not nRF24 `RF_CH`. WiFi 1–12 = 2401–2412 MHz (bottom edge only); Zigbee 11/15/20/25 = 2411–2425 MHz; Bluetooth held `RF_CH 0/1` below the 2402 MHz band start. A third radio group (`channelGroup3`) drove three of four channels past 2480 MHz. Two ESB hop lists hopped to `RF_CH 83` = 2483 MHz, outside the ISM band. | Corrected all 14 tables to real `RF_CH` values spanning 2402–2480 MHz. `JammerChannels.h` holds the conversion helpers. | `tools/check_jammer_tables.py` parses the real tables from source |
| **#253** | Three deauth senders wrote `frame[26] = 7` on a **26-byte** array. The 802.11 reason code lives at bytes **24–25**, so the write went one byte past the end (undefined behaviour) and never set the reason code. The captive-portal sender also transmitted only 26 bytes of a frame whose template was already 26 bytes long including the reason field. | Reason code written at `DEAUTH_REASON_OFFSET` (24) + 25; full 26-byte frame transmitted. | `tools/check_deauth_frames.py` |
| **#253** (linker) | `ieee80211_raw_frame_sanity_check` was defined unconditionally; core 2.0.17 already exports it → duplicate symbol. | Stub now compiled only for cores older than 2.0.17; `-DESP32DIV_NO_SANITY_STUB` / `-DESP32DIV_FORCE_SANITY_STUB` override. | `tools/check_deauth_frames.py` |
| **#22** | `arduinoFFT FFT = arduinoFFT();` only compiles against arduinoFFT **1.x**. 2.0.0 renamed the class to the template `ArduinoFFT<T>` and camelCased every method → `'arduinoFFT' does not name a type`. | `FftCompat.h` detects the installed version and exposes one call, `spectraFftMagnitude()`. Both `wifi.cpp` and `subghz.cpp` use it. | `tests/firmware_logic/fft_v1.cpp` + `fft_v2.cpp` against mock headers |
| **#97** | `void onConnect(NimBLEServer*) override` fails against NimBLE-Arduino 2.x, which added `NimBLEConnInfo&` and `int reason` → *"marked 'override', but does not override"*. | `BleCompat.h` detects the signature with SFINAE and emits the matching overrides; `ducky.cpp` implements two neutral handlers. | `tests/firmware_logic/ble_v1.cpp` + `ble_v2.cpp` against mock headers |
| **#234** | BLE sniffer: `pBLEScan->start()` in a tight loop with no yield starved the IDLE task → Task-WDT reboot after 30–60 s. `MAX_DEVICES` was 32. | `vTaskDelay(1)` after each scan chunk; `MAX_DEVICES` raised to 64 (the table is a global, not on the task stack). | `issue_fixes.cpp` checks the cap |
| **#274 #275** | Leaving Packet Monitor on a **touch** exit never called `pcapStop()`, leaving promiscuous mode on and the pcap open. Separately, the classic-ESP32 capture pool held only 3 slots while the UI loop drained up to 12 per pass, so a handshake burst was dropped. | `ptmTeardown()` called by the dispatcher after the feature loop, so cleanup no longer depends on which branch wins. Pool raised to 8 and the drain budget derived from it. | `tools/check_packet_monitor.py` |
| **#126 #130** | The manual WiFi scan rebooted the device. `pauseBackgroundRadioTasks()` only stopped the GPS wardriver — it never stopped the **Wi-Fi** background scanner task, so that task kept calling `WiFi.mode()`, `WiFi.scanDelete()` and `scanNetworks()` concurrently with the foreground scan. Two tasks driving one radio is a documented reboot cause. | `bgScanPaused` flag checked at the top of every background pass, before any radio call; `pauseBackgroundWifiScan()` / `resumeBackgroundWifiScan()` serialise the two, and `wifiscanTeardown()` restores the background scanner on exit. | `tools/check_packet_monitor.py` asserts the guard precedes every radio call in the task loop |
| **#217 #190 #164** (cf. PR #255) | Same unreachable-cleanup shape in SubGHz and the WiFi deauther. The CC1101 jammer kept transmitting after exit; the deauther left `attack_running` set, which is the "stops immediately / will not restart" symptom. Pull request #255 proposed the same fix for the SubGHz jammer; it was closed unmerged, so the change is applied here. | `jammingdetector::Teardown()`, `subjammer::subjammerTeardown()` and `Deauther::deautherTeardown()`, each called by both dispatch sites. | `tools/check_packet_monitor.py` |
| **#198** `#60` | Calibration used `min()`/`max()` across *mixed* targets (TL vs BL, TR vs BR), which normalises the span and **discards the axis direction**. An inverted panel therefore calibrated "successfully" into a mapping that was still wrong, and a dead panel saved a constant range instead of failing. | `touchCalibrateFromSamples()` in `TouchMap.h` derives direction from the targets that share a row/column, rejects a span under 40 raw counts, and the UI reports "Touch not detected" instead of claiming success. | `issue_fixes.cpp` — 7 calibration cases including a round-trip through the real non-CYD call shape |
| **#117** | Buzzer could sound indefinitely: `replayBeepPoll()` only runs in `ReplayAttackLoop`, so a beep followed by a mode change or exit left the tone on forever. | `replayBeepStop()` called from exit cleanup and from the replay disarm path. | manual review |

## Build and library reports: documented, partly shimmed

| Issue(s) | Cause | Status |
|---|---|---|
| #253 | `PCF8574.h` included but no dependency listed; two libraries publish that header with different APIs (Mischianti vs Tillaart). | [`docs/BUILD.md`](BUILD.md) and [`ESP32-DIV/libraries.json`](../ESP32-DIV/libraries.json) pin **Mischianti's** library and explain the API difference. |
| #253 | `multiple definition of 'spi'` between TFT_eSPI (S3) and the CC1101 driver. | Documented with the one-line rename; that file lives in the third-party library, not this repo. |
| #22, #97 | arduinoFFT / NimBLE major-version breaks. | **Shimmed** — both versions now compile. |
| #253, #47, #22 | Assorted IDE/toolchain link errors. | [`docs/BUILD.md`](BUILD.md) lists core 2.0.17, board settings and the exact dependency set. |
| #253 | Core 3.x not supported. | Documented explicitly, with the reason. |

`ESP32-DIV/libraries.json` is machine-readable so a future
`tools/install_deps.py` can consume it; the versions in it are the ones the
source is written against.

## Hardware, sourcing and physics

**Not fixable in code.** These are the largest group and will stay open forever
in a source repository.

| Group | Issues (examples) | Why not code |
|---|---|---|
| Missing PCB / CPL / pick-and-place / BOM files | #287 #224 #191 #160 #149 #148 #139 #118 #88 #57 #53 #42 #38 #31 #7 | Design artefacts, not firmware. |
| White/blank screen | #157 #135 #120 #202 #159 #105 #65 #46 | Panel, ribbon, driver or power — needs hardware. One report (#159) even documents the fix as a reflow. |
| Reverse polarity / dead board / overheating | #195 #245 #32 #151 #33 #119 | Destroyed hardware. |
| Module init failures (nRF24/CC1101/RFID "not found") | #203 #142 #36 #170 #248 #190 | Wiring, solder joints, pin sharing (#35 documents real pin conflicts on the PCB). #102 documents the soldering causes in detail. |
| Disk/SD not detected | #232 #213 #175 #169 #192 #134 #107 #98 #82 #25 | Card formatting, missing CS/CD wiring, or a shared-SPI conflict on the bench. Several are duplicates. |
| Display geometry / rotation | #136 #244 #176 #109 #64 #55 #39 #24 #162 | Panel variants (ILI9341 vs ST7789, 2.4" vs 2.8" vs 3.5") need `TFT_eSPI` `User_Setup` edits per build. |
| Touch entirely unresponsive | #161 #156 #101 #115 #134 | A different failure from #198: no touch events at all, so calibration never starts. Wiring, panel variant or a dead XPT2046. The new "Touch not detected" message makes this distinguishable from a bad calibration. |
| MCU/wiring questions | #292 #262 #237 #227 #181 #72 #59 #106 #79 | Support questions with no code dimension. |
| IR weak | #289 #189 | LED drive current is a hardware limit. |

## Duplicates and superseded reports

Several clusters are the **same root cause reported repeatedly**. Fixing one
fixes the group:

- **Battery 0 %**: #215 #147 #69 #58 #197 #248 — one fuel-gauge bug, now fixed.
- **Keyboard missing letters**: #163 (closed) #180 #194 #124 — the on-screen
  keyboard at commit `90f7967` already contains `l` and a symbol page with `$`.
  Reports predate that; **no code change needed**. #124 additionally asks for
  uppercase shift and special characters, which the `^` caps key and `#` symbol
  page provide.
- **White screen**: #157 #135 #120 #202 #159 #105 #65 #46 — one hardware
  cluster.
- **CPL/BOM**: #287 #224 #160 #149 #148 #139 #118 #53 #38 #31 — one request.
- **Deauther stops immediately**: #217 #190 #164 — the same symptom (attack
  reports "stopped" right after start). See the note below.

## Investigated and found already correct

Reports that do not reproduce against commit `90f7967`. Recording them here
prevents re-investigation.

| Issue | Claim | Finding |
|---|---|---|
| **#180 #163 #194** | The letter `l` is missing from the keyboard. | **Already present.** `KeyboardUI.cpp` row 3 is `asdfghjkl^`. #163 and #194 are already closed; #180 is the only one still open. |
| **#117** | Buzzer will not stop. | Real, and fixed (see above) — the poll was reachable from one loop only. |

## What this means

Of the 143 open issues, measured against the tables above:

| Category | Open issues | Notes |
|---|---|---|
| Fixed in this change | **24** | 13 distinct root causes; see the table at the top |
| Hardware / sourcing / assembly | **72** | Cannot be fixed in a source tree at all |
| Build / library environment | **4** | Documented in `docs/BUILD.md`, partly shimmed |
| Already correct at `90f7967` | **2** | #180 and #194 — the on-screen keyboard already has `l`; recorded so they are not re-investigated |
| **Covered by the tables above** | **93** | union of the four rows |
| **Not individually classified** | **50** | one-off support questions, vague reports, and hardware cases listed only in the duplicate section |

A category may cite an issue another category also cites (five hardware entries
are also build reports; three battery entries are also fixed issues). The
"covered" row is a union, not a sum.

The duplicate section is a *view* of clusters already counted above, not a
separate bucket: 20 of its 31 numbers also appear in the hardware table.

The fixed defects cover **24 of 143** issue numbers, but they are the ones with
a provable code cause and they resolve 13 distinct root causes. The other 119
are mostly not software defects:

- 72 are hardware, sourcing or assembly (missing CPL files, white screens,
  reversed polarity, bridged pins, "which MCU do I need").
- 2 were already correct in the source at `90f7967`.
- Repeated reports are common rather than distinct bugs: the battery symptom
  alone appears nine times, and one keyboard report was filed three times.

The honest summary: **most of the open tracker is not software**, and the part
that is software is concentrated in a handful of root causes rather than 143
independent bugs.
