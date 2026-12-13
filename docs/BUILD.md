# Building the firmware

This repository does **not** vendor third-party Arduino libraries. The
authoritative dependency list, with pinned versions, is
[`ESP32-DIV/libraries.json`](../ESP32-DIV/libraries.json).

Everything below was verified by compiling the pure-logic headers on the host.
The full sketch **is now compiled in CI** for all three board profiles by
[`.github/workflows/compile-firmware.yml`](../.github/workflows/compile-firmware.yml),
against core 2.0.17 and the exact library revisions in `libraries.json`. That
job is what validates this document: if a pin here is wrong, it fails.

Compiling is still not the same as running. Nothing here has been executed on
hardware, so the behaviour of the radios, the display and the touch panel
remains unverified.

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

## Flashing from a browser (no toolchain)

If you just want the firmware on a board, skip everything below. CI builds a
self-contained web installer:

```
python3 tools/make_web_installer.py --out dist   # manifests + page
python3 tools/serve_web_installer.py dist        # http://localhost:8080
```

Open it in **Chrome or Edge on desktop** and press Install. Web Serial needs a
secure context, and `http://localhost` counts as one — which is why the helper
serves a folder rather than telling you to open the file directly. Opening the
page from disk renders it but leaves the install button inactive; that is Web
Serial's rule, not a bug in the page.

Each profile is one merged image at offset 0 covering bootloader, partition
table and application, so a blank chip is written completely:

| Board | File | esptool chip |
|---|---|---|
| V2 | `esp32-div-v2-merged.bin` | `esp32s3` |
| V1 | `esp32-div-v1-merged.bin` | `esp32` |
| CYD | `esp32-div-cyd-merged.bin` | `esp32` |

```
esptool.py --chip esp32s3 --baud 921600 write_flash 0x0 esp32-div-v2-merged.bin
```

CI checks each merged image before publishing it: it must begin with the ESP
image magic `0xE9`, be a plausible size for a 16 MB part, and contain an
application image at `0x10000`. That catches a truncated or mis-merged file,
which `esptool merge_bin` exiting 0 does not.

**What the installer cannot do:** it flashes firmware. It cannot tell you
whether the radios, display or touch panel work, and it does not calibrate the
touch panel. Run **Settings → Touch Calibrate** after first boot.

## Flashing it onto a board

The steps below are the complete path from a fresh machine to a running
device. The compile half is verified in CI; the **upload and first-boot half
has still not been executed**, because this environment has no hardware and
cannot reach a board. Steps 1, 3, 5 are exercised by the compile workflow on
every PR; steps 6 and 7 are untested.

### 1. Install the core and the libraries

```bash
arduino-cli config init
arduino-cli config add board_manager.additional_urls \
  https://raw.githubusercontent.com/espressif/arduino-esp32/gh-pages/package_esp32_index.json
arduino-cli core update-index
arduino-cli core install esp32:esp32@2.0.17
```

Then install the libraries at the versions in
[`libraries.json`](../ESP32-DIV/libraries.json):

There are 12 entries. Several are not in the Arduino library index at the
pinned version, so git is the reliable way:

```bash
cd ESP32-DIV && mkdir -p libraries && cd libraries
g() { git clone --depth 1 --branch "$2" "https://github.com/$1.git" "$(basename "$1")"; }
g Bodmer/TFT_eSPI                    V2.5.43
g xreef/PCF8574_library              v2.4.0
g PaulStoffregen/XPT2046_Touchscreen v1.4
g h2zero/NimBLE-Arduino              1.4.3    # also provides NimBLEHIDDevice.h
g sui77/rc-switch                    2.6.4
g LSatan/SmartRC-CC1101-Driver-Lib   v3.0.2
g kosme/arduinoFFT                   1.6.2
g nRF24/RF24                         v1.4.11
g crankyoldgit/IRremoteESP8266       v2.8.6
g adafruit/Adafruit-PN532            1.3.4
g bblanchon/ArduinoJson              v7.4.3
```

Placing them in `ESP32-DIV/libraries/` makes Arduino build against exactly
these revisions, with no dependency on whatever is installed globally.

### `IRremoteESP8266`, not `IRremote` — they are different libraries

`ir.cpp` includes `<IRremoteESP8266.h>`, which **only**
`crankyoldgit/IRremoteESP8266` provides. `Arduino-IRremote` is a different
library that also ships `IRrecv.h` and `IRsend.h`, so pinning the wrong one
fails on a single missing header rather than looking like a wrong library.

`tools/check_includes_covered.py` enforces this: it compares every
angle-bracketed `#include` in the sketch against `libraries.json` and fails if a
header has no owner.

Four libraries were originally missing from `libraries.json` entirely —
`IRremoteESP8266`, `Adafruit_PN532`, `ArduinoJson`, and NimBLE's HID header.
The build would have failed on the first missing header; nothing in the
repository noticed, because nothing compared includes against the manifest.

`ELECHOUSE_CC1101_SRC_DRV` needs 3.0.2+ — see step 2.

### 2. The CC1101 driver: do not use the bundled zip

`Libraries/SmartRC-CC1101-Driver-Lib-master.zip` in this repository contains
driver **2.5.7**, which declares a global `bool spi` at
`ELECHOUSE_CC1101_SRC_DRV.cpp:45`. That symbol collides with TFT_eSPI and
produces the linker error reported in #253. The zip is kept for reference
only.

Install 3.0.2 or newer from `LSatan/SmartRC-CC1101-Driver-Lib` (git clone into
your `libraries/` folder). 3.0.x removes the collision, keeps the
`ELECHOUSE_CC1101_SRC_DRV.h` wrapper and the `ELECHOUSE_cc1101` global, and
provides all 14 methods the sketch calls.

If you are stuck on 2.5.x, patch that one line to `bool spi_ = 0;` and rename
its uses — but upgrading is the supported path.

### 3. TFT_eSPI must be configured, and the sketch cannot do it for you

This is the step that blocks most builds. TFT_eSPI reads its pin assignment
from a `User_Setup.h` inside the library, **not** from the sketch. A stock
TFT_eSPI install targets a different display and will either show nothing or
fail to compile.

This repository ships the correct configuration for each board:

| Board | File to copy | Driver defined |
|---|---|---|
| ESP32-DIV V2 | `Libraries/User_Setup v2.h` | `ILI9341_DRIVER` |
| ESP32-DIV V1 | `Libraries/User_Setup v1.h` | `ILI9341_DRIVER` |
| CYD | `Libraries/User_Setup cyd.h` | `ILI9341_2_DRIVER` |

Note the CYD uses `ILI9341_2_DRIVER`, not `ILI9341_DRIVER`. They are different
drivers in TFT_eSPI, and using the wrong one renders incorrectly or not at all.
Copying the file wholesale is why this works; hand-editing a stock setup is why
it usually does not.

Copy the one matching your board over
`libraries/TFT_eSPI/User_Setup.h`, replacing the existing file. Do this after
every TFT_eSPI reinstall or update, since reinstalling overwrites it.

To confirm it took effect, `libraries/TFT_eSPI/User_Setup_Select.h` must not
include a stock setup instead — the sketch relies on the `ILI9341_DRIVER`
selection and the SPI pins defined in those files.

### 4. Select the board in the sketch

`ESP32-DIV/BoardConfig.h` selects the target. Exactly one line must be
uncommented:

```c
// #define BOARD_CYD
// #define BOARD_ESP32_DIV_V1
#define BOARD_ESP32_DIV_V2
```

The sketch has a compile-time guard (`shared.h`) that errors if you select
zero boards or more than one, so a mistake here fails the build rather than
misbehaving at runtime.

### 5. Compile

The sketch folder must be named `ESP32-DIV` to match `ESP32-DIV.ino`. If you
cloned this repository, it already is.

```bash
# ESP32-DIV V2 is an ESP32-S3 board
arduino-cli compile --fqbn esp32:esp32:esp32s3:FlashSize=16M,PartitionScheme=min_spiffs,PSRAM=opi \
  ESP32-DIV

# V1 and CYD are classic ESP32
arduino-cli compile --fqbn esp32:esp32:esp32:FlashSize=16M,PartitionScheme=min_spiffs \
  ESP32-DIV
```

| Setting | Value |
|---|---|
| Flash size | 16 MB |
| Partition scheme | Minimal SPIFFS |
| PSRAM (V2 only) | OPI PSRAM |

### 6. Flash

```bash
# find the port
arduino-cli board list

# upload
arduino-cli upload -p /dev/ttyUSB0 --fqbn esp32:esp32:esp32s3:FlashSize=16M,PartitionScheme=min_spiffs,PSRAM=opi \
  ESP32-DIV
```

On Windows the port is `COM3` or similar. If the board does not appear, it
usually needs a USB-serial driver (CP210x or CH340) and a data-capable USB
cable — a charge-only cable is a common and confusing failure.

If upload fails with "Failed to connect to ESP32", hold the **BOOT** button
while the upload starts, then release. Some boards need this every time.

### 7. First boot

The first boot shows a splash and then the menu. If the screen stays blank:

1. **Blank but the board is alive** (USB enumerates): the TFT_eSPI setup is
   wrong — redo step 3.
2. **Blank and the board is not enumerating**: the flash did not complete —
   redo step 6.
3. **Garbled or offset image**: wrong driver in the `User_Setup` file. The V2
   and V1 configs use `ILI9341_DRIVER`; if your panel is ST7789, you need a
   different setup file, and the pin numbers in `shared.h` still apply.

Touch will be uncalibrated on first boot. Run **Settings → Touch Calibrate**
and follow the prompts; the calibration is stored in EEPROM and survives a
reflash of the firmware (but not an EEPROM erase).

### 8. If it does not build

Run `python3 tools/audit_dependencies.py` first — it catches the library
problems that account for most reports, including the CC1101 and IRremote
traps above. If that passes, open an issue with all of:

1. the full compile output (not just the last line),
2. `arduino-cli core list` and `arduino-cli lib list`,
3. which `User_Setup` file you copied and from where,
4. the board you selected in `BoardConfig.h`.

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
