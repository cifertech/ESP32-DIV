# Building the firmware

This repository does **not** vendor third-party Arduino libraries. The
authoritative dependency list, with pinned versions, is
[`ESP32-DIV/libraries.json`](../ESP32-DIV/libraries.json).

Everything below was verified by compiling the pure-logic headers on the host.
The full sketch has **not** been built here: no ESP32 toolchain is installed in
this environment. Treat the pin numbers and library expectations as
documentation of intent, not as a tested build recipe.

## Toolchain

| Setting | Value |
|---|---|
| Arduino IDE | 2.x, or `arduino-cli` 1.x |
| ESP32 core | **2.0.17** (3.x is not supported yet) |
| Board | ESP32S3 Dev Module (V2) / ESP32 Dev Module (V1, CYD) |
| Flash size | 16 MB |
| Partition scheme | Minimal SPIFFS |
| PSRAM | OPI PSRAM |
| Upload speed | 921600 |

### Why core 2.0.17 and not 3.x

`ESP32-DIV/wifi.cpp` builds raw 802.11 frames and relied on an
`ieee80211_raw_frame_sanity_check` override. Core 2.0.17 already exports that
symbol, so the override is now compiled only for older cores
(`ESP32DIV_NO_SANITY_STUB` / `ESP32DIV_FORCE_SANITY_STUB` control it
explicitly). The 3.x Wi-Fi API also changed enough that the sketch has not been
ported; do not expect a 3.x build to succeed.

## Dependency notes

Three upstream build reports (#22, #97, #253) are library-version problems
rather than sketch bugs. The sketch now compiles against either major version
where practical, but pinning is still the supported path.

### `PCF8574` — Renzo Mischianti's library, not Rob Tillaart's (#253)

Two libraries publish a `PCF8574.h`. The sketch uses the Mischianti API
(`PCF8574 pcf(addr)`, `pcf.pinMode(...)`, `pcf.begin(addr)`). Rob Tillaart's
library has the same header name and a different API, and will not compile.
Install **PCF8574 by Renzo Mischianti**, published from `xreef/PCF8574_library`
(2.4.0 is the version verified against this sketch).

### `arduinoFFT` — 1.x and 2.x both work now (#22)

arduinoFFT 2.0.0 renamed the class from `arduinoFFT` to the template
`ArduinoFFT<T>` and camelCased the methods. `ESP32-DIV/FftCompat.h` detects
which is installed (via the presence of the legacy `FFT_FORWARD` /
`FFT_WIN_TYP_HAMMING` macros) and drives the right call:

```cpp
spectra_fft::spectraFftMagnitude(vReal, vImag, samples);
```

Force a version with `-DSPECTRA_FFT_V1=1` or `-DSPECTRA_FFT_V2=1`.
Both paths are covered by `tests/firmware_logic/fft_v1.cpp` and `fft_v2.cpp`
against mock headers.

### `IRremote` — pin 2.8.1, not 3.x

The sketch uses the IRremote 2.x API:

```cpp
static IRrecv s_recv(kRecvPin);
static decode_results s_results;
if (s_recv.decode(&s_results)) { ... }
```

`IRrecv` and `decode_results` were removed in IRremote 3.0 — the 3.x tree does
not even ship `IRrecv.h`, so a 3.x install fails with "IRrecv.h: No such file
or directory". Install **2.8.1**.

Note that 2.8.1's `library.properties` still reads `version=3.0.0`, so Library
Manager advertises the 3.x line and will offer to "update" you into a build
break. Do not accept it; select 2.8.1 explicitly.

### `NimBLE-Arduino` — 1.x and 2.x both work now (#97)

NimBLE-Arduino 2.0 made connection callbacks take a `NimBLEConnInfo&` and added
`int reason` to `onDisconnect`. `ESP32-DIV/BleCompat.h` detects the installed
signature with SFINAE and emits the matching overrides, so the sketch keeps one
set of handlers:

```cpp
class ServerCB : public BleServerCallbacks {
  void onBleConnected(NimBLEServer*) override { ... }
  void onBleDisconnected(NimBLEServer*, int reason) override { ... }
};
```

Force 1.x with `-DSPECTRA_NIMBLE_V1=1`. Both paths are covered by
`tests/firmware_logic/ble_v1.cpp` and `ble_v2.cpp` against mock headers.

### `ELECHOUSE_CC1101_SRC_DRV` — use 3.0.2 or newer (#253)

Versions 2.5.x declare a global `bool spi` at line 45 of
`ELECHOUSE_CC1101_SRC_DRV.cpp`. TFT_eSPI's ESP32-S3 path declares an `SPI`
object, and on core 2.0.17 the two collide:

```
multiple definition of `spi'
```

**Install 3.0.2 or newer.** It removes the global, keeps every method this
sketch calls (`Init`, `setMHZ`, `SetTx`, `SetRx`, `setSidle`, `setSpiPin`,
`setCCMode`, `setGDO`, `setModulation`, `setPA`, `setRxBW`, `getRssi`,
`SpiStrobe`, `SpiWriteReg`), and it keeps `<ELECHOUSE_CC1101_SRC_DRV.h>` as a
wrapper that forwards to `SmartRC_CC1101.h`, so the sketch's include and
`ELECHOUSE_cc1101` global both still work unchanged.

If you are stuck on 2.5.x, patch that one line instead:

```cpp
// ELECHOUSE_CC1101_SRC_DRV.cpp, line 45
bool spi = 0;   // ->   bool spiBusActive = 0;
```

…and update its references in the same file. Otherwise comment out the CC1101
module in `subconfig.h` to get a build.

## Battery reporting on V2

V2 has no battery ADC divider. Battery state comes from an **IP5306-I2C** fuel
gauge at I2C address `0x75`, register `0x78`. `ESP32-DIV/FuelGauge.h` decodes
the four-step level ladder; `readBatteryVoltage()` polls it every 1.5 s and
maps the result into the 3.00–4.20 V window the status bar already draws.

If the gauge is absent (V1, CYD, bench builds) the function returns the
"unknown" sentinel and the status bar shows `N/A`. It never shows a fabricated
`0%` — that was the bug behind #215, #147, #69, #58, #197 and #248.

There is no host-side tool for the gauge. On a live device, open the serial
monitor at 115200 and look for the probe line at boot:

```
[FUEL] IP5306 found at 0x75
```

If it prints `[FUEL] IP5306 not found; battery state unknown`, the gauge did not
answer — check that the board really is a V2 and that the I2C bus is populated
(`pcf.begin()` auto-detect in `initPcf8574Buttons()` scans `0x20`-`0x27`; the
gauge sits at `0x75`).

## Reporting a build problem

Include all of:

1. ESP32 core version (`arduino-cli core list`)
2. The full compile error, not just the last line
3. Library versions (`arduino-cli lib list`)
4. Board profile from `ESP32-DIV/shared.h` (`BOARD_ESP32_DIV_V2`, `_V1`, or
   `BOARD_CYD`)

Most "it will not compile" reports in the tracker reduce to a library major
version or the wrong `PCF8574`.

## Checking the pins yourself

`ESP32-DIV/libraries.json` is the machine-readable pin list. Two commands
check it:

```
python3 tools/audit_dependencies.py            # offline, part of the host tests
python3 tools/audit_dependencies.py --online   # also resolves every pin on GitHub
```

The offline form verifies that every entry parses, has a real `owner/repo`
source, and — the check that matters — that the pinned **major version still
contains the API the sketch actually calls**. That is the failure mode behind
three of the build reports in the tracker: a pin that exists but cannot compile
the sketch. `IRremote` 3.x is the clearest case, since it does not ship
`IRrecv.h` at all.

The `--online` form resolves each pin against the GitHub tag list, so a pin to
a deleted or renamed repository is caught rather than discovered by a user. It
runs on a weekly schedule in CI rather than on pull requests, so a GitHub API
hiccup cannot redden an unrelated PR.

If you edit `libraries.json`, run both. The offline check is in
`tests/run_all.sh`, so it also runs in CI on every PR.
