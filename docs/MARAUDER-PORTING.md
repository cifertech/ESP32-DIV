# What can move over from ESP32Marauder

[ESP32Marauder](https://github.com/justcallmekoko/ESP32Marauder) is a much
larger and more mature project than SPECTRA/ESP32-DIV. This note records what
was actually evaluated, what was taken, and what was deliberately not — so the
answer is not "it is too different" hand-waving.

## Licence: MIT, so porting is possible

GitHub's licence detector reports `license: none` for Marauder, which is wrong
and worth stating loudly: the repository **does** contain a `LICENSE` file, and
it is MIT.

```
MIT License
Copyright (c) 2020 Just Call Me Koko
```

MIT permits use, modification, and redistribution provided the copyright notice
and permission notice are retained. Anything taken from Marauder into this
repository must carry that attribution. The detector missing the file is not a
licence problem, but it means the licence is easy to overlook — hence this note.

## Feature overlap is high, so most of it is redundant

Both projects do packet monitoring, beacon spamming, deauth, WiFi scanning, and
BLE work. Copying comparable features wholesale would mean replacing working,
tested code with untested code for no functional gain. Marauder's value here is
in **specific self-contained logic**, not in its feature list.

## What was portable, and what was taken

Marauder's genuinely dependency-free units were identified by checking their
include lists:

| File | Includes | Verdict |
|---|---|---|
| `PcapHeader.h` | `<stddef.h> <stdint.h>` | Portable. DIV already writes PCAP; see below |
| `WigleFormat.h` | `<stdint.h>` | Portable. Taken (the bounds convention) |
| `IPv4Range.h/.cpp` | `<cstdint>` | Portable, but DIV has no ARP-scan equivalent to use it |
| `MarauderMacAddress.h/.cpp` | `<stdint.h> <string.h>` | Portable, overlapping DIV's own MAC helpers |

### Taken: the WiGLE 5 GHz channel bound

The useful thing in `WigleFormat.h` is not the CSV header — DIV's header was
already byte-identical — but the **channel range convention**:

```cpp
constexpr uint16_t wigleFrequencyMHz(uint16_t channel) {
  return (channel >= 1 && channel <= 13)
    ? 2407 + (channel * 5)
    : (channel == 14)
      ? 2484
      : (channel >= 32 && channel <= 177)   // <- upper bound
        ? 5000 + (channel * 5)
        : 0;
}
```

DIV had no upper bound. That is a real defect, not a style difference:

- `ESP32-DIV/wifi.cpp` `pcapChannelToFreqMHz()` used `channel >= 32`, so a
  corrupt or hostile packet claiming channel 200 wrote **6000 MHz** into the
  PCAP file — a frequency that is not a Wi-Fi channel.
- `ESP32-DIV/gps.cpp` `wardWifiChannelToMHz()` had the same shape, and that
  value goes into the `Frequency` column of a WiGLE CSV that is **uploaded to a
  public database**. An invented frequency there pollutes shared data.

Both now cap at 177 (5885 MHz) and return 0 outside the band, matching WiGLE and
Marauder. `tools/check_channel_freq.py` enforces it, and is negative-tested.

No Marauder source was copied: the bound is a published band-plan fact, applied
to DIV's own functions. The convention is credited here.

## What was evaluated and not taken

| Marauder area | Why not |
|---|---|
| `EvilPortal`, `CensorText`, `Knowledge` assets | Large HTML assets and a different portal architecture; DIV has its own captive portal |
| `SDInterface`, `Buffer`, `CommandLine` | Marauder's own storage/serial abstraction; DIV has a different one, and swapping it touches every module |
| `AXP192`, `BatteryInterface` | DIV reports battery via IP5306 + ADC instead; adding AXP192 buys nothing without that hardware |
| M5Stick / Flipper / Xiao LED drivers | Board-specific to hardware DIV does not support |
| `WiFiScan`, `ReconMission`, `TargetList*` | Deeply coupled to Marauder's state machine and UI; re-implementing it would be a rewrite, not a port |
| `RemoteId*`, `CsiMotionMonitor` | Genuinely new capabilities, but each needs a UI, storage, and its own validation. Out of scope without hardware to test on |

The last row is worth being explicit about: those are the features where
Marauder offers something DIV does not. They are also the ones that cannot be
ported responsibly here, because none of it can be compiled or run in this
environment.

## Tooling and process (this is where most of the value was)

Marauder's CI is a full firmware release pipeline. Several ideas were portable;
two were adopted outright.

### Adopted: a per-board compile matrix

`.github/workflows/build_parallel.yml` compiles the sketch for ~25 boards from a
single-row-per-board matrix, each row carrying its own core version, library
versions, and TFT setup file. It sets `fail-fast: false` so one broken board
does not hide the other failures.

This project had **no compile step at all** — the firmware had never been built
for its target, which is the caveat attached to every claim in these docs. The
new `.github/workflows/compile-firmware.yml` is the same shape scaled to three
profiles (V2 / V1 / CYD).

Two details worth keeping from their approach:

- **Libraries are cloned by git ref, not installed from the library index.**
  The index cannot express an exact tag for every entry, and several of this
  project's pins (IRremoteESP8266, the CC1101 driver at 3.x) are not there at
  the right version. Cloning into the sketch's `libraries/` folder pins
  revisions exactly.
- **TFT_eSPI setup selection is verified, not assumed.** Their workflow greps
  the selected setup and fails the job with `::error::` if the expected file is
  not active. `tools/test_tft_workflow_configuration.py` then tests the
  workflow file itself, so the guard cannot be quietly deleted. The equivalent
  here checks that the copied setup actually contains a `*_DRIVER` define and a
  TFT pin map.

### Adopted: a host-native unit test environment

`platformio.ini` defines `[env:native]` with `build_src_filter` listing the
specific source files that compile on a host, so pure logic is tested natively
with Unity and coverage (`--coverage`, gcovr, Codecov). This project does the
same thing more simply in `tests/run_all.sh`, which this work extended from 24
to 29 check groups.

### Considered, not adopted

| Marauder tooling | Verdict here |
|---|---|
| `close_stale.yml` (`actions/stale`) | Not adopted. It closes issues after 132 days of inactivity, and this project's tracker is mostly hardware reports that stay valid for months. Auto-closing them would destroy the classification in `docs/ISSUE-TRIAGE.md`. |
| `build_installer_manifests.yml` + `tools/installer_manifest.py` | Not adopted. It generates ESP Web Tools manifests so users flash from a browser. Genuinely good, but irrelevant until this firmware has been compiled and released at all. |
| `nightly_build.yml` | Not adopted. Nightly builds of a sketch that has never built once would only produce noise. The compile matrix is the prerequisite. |
| `tools/release_notes.py`, `recon_report.py` | Project-specific. |
| Repository `FlashFiles/`, `PCBs/`, `mechanical/`, `schematics/` | Hardware artefacts for Marauder's own boards; not applicable. |

The stale-issue policy is the one worth stating explicitly: **absence of
activity is not evidence that a hardware problem was fixed.**

## If you want to port further

1. **Check the licence header first.** MIT requires keeping the copyright
   notice. Files derived from Marauder need it in the file, and a line in this
   document.
2. **Prefer the dependency-free units.** Anything that includes Marauder's own
   headers pulls in its state machine.
3. **Expect library drift.** Marauder tracks newer ESP32 cores than the 2.0.17
   this project pins. Code that compiles there may use APIs that do not exist
   in 2.0.17.
4. **Add a checker.** Every fix in this project is paired with a tool that
   fails when the fix is reverted; a ported unit should get the same treatment
   or it will silently drift.

## Fox Hunt (second port, 2026-12)

The "if you want to port further" list above said to prefer dependency-free
units. `FoxHuntTarget` is the best example found so far: 32 lines of `.cpp`,
zero includes beyond its own header, and no reference to Marauder's state
machine, UI, or storage.

### What was taken

Four functions, kept in `ESP32-DIV/FoxHunt.h` with the MIT notice:

| Function | Why it is here |
|---|---|
| `macMatches` | Frame-to-target comparison. Needed by every hunt. |
| `targetIsStale` | `now - lastSeen > timeout`, done in unsigned arithmetic so `millis()` wraparound is handled. The wrap is the part that is easy to get wrong and hard to notice: a naive `now > lastSeen + timeout` reports a target that is present as gone once every 49 days. |
| `nextChannel` | Hops 1..13 and wraps. |
| `shouldUpdateChannel` | Not called; kept because it documents the Bluetooth exclusion. |

### What was written here, not taken

- **The screen** (`FoxHuntScreen.cpp`). Marauder's hunt is one branch of a
  much larger `WiFiScan` state machine; there is nothing self-contained to
  lift. This screen uses this project's own `drawStatusBar`,
  `featureClearContent`, and touch-nav conventions.
- **Trend hysteresis** (`trendFrom`). Marauder shows a raw RSSI. While walking,
  a raw number that moves 1-2 dB is noise, and displaying it as movement is
  worse than not displaying it, so a change only counts at 3 dB.
- **RSSI thresholds** (`rssiBars`, `isClose`). Written to match this project's
  existing status-bar bar count.
- **The MAC parser** (`parseMac`). Marauder receives its target from its own
  UI. This one accepts `:`/`-`/bare hex and rejects broadcast, null, and
  mixed-separator input, because a target of `FF:FF:FF:FF:FF:FF` would match
  every frame and produce a hunt that is always "very close".

### Why Fox Hunt needed a checker

Adding a 4th item to a 3-slot array is valid C. The extra initialiser is
silently discarded, so the menu entry vanishes with no diagnostic — and the CI
compile matrix would not fail. `tools/check_menu_arrays.py` compares every
`*_items` / `*_icons` initialiser against its declared constant. It is
negative-tested: reverting the constant to 3 fails with
"4 entries but WIFI_PAGE1_FEATURES = 3".

The preview's menu is hand-maintained in `web/device/menu-data.js`, which is a
second place to forget. `tests/js/device_preview_test.mjs` now reads
`WIFI_PAGE0_FEATURES` / `WIFI_PAGE1_FEATURES` out of the sketch and compares,
instead of asserting the literal `8+3` it used to assert.

### What this does not claim

The hunt has never run against a real transmitter. The channel hop, the
promiscuous callback and the drawing calls compile for all three board
profiles, and the pure logic is covered by host tests, but "it finds the AP in
the next room" is untested. The browser preview is a scripted walk, not a
measurement, and says so on the screen.
