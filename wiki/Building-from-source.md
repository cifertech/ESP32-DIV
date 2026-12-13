# Building from source

The authoritative procedure is [`docs/BUILD.md`](https://github.com/deoviron3d/ESP32-DIV/blob/main/docs/BUILD.md)
in the repository. This page is the short version and the parts people get
wrong.

## Toolchain

| Setting | Value |
|---|---|
| Arduino IDE | 2.x, or `arduino-cli` |
| ESP32 core | **2.0.17** — 3.x is not supported |
| Flash size | 16 MB |
| Partition scheme | Minimal SPIFFS |
| PSRAM | OPI PSRAM (V2 only) |

Core 3.x will not build: `wifi.cpp` builds raw 802.11 frames and the 3.x Wi-Fi
API changed enough that the sketch has not been ported.

## The three things that break builds

**1. `TFT_eSPI` configuration is not in the sketch.** The library reads its pin
map from a file inside its own folder. Pick the right one:

```bash
cp "Libraries/User_Setup v2.h"  <arduino>/libraries/TFT_eSPI/User_Setup.h   # V2
cp "Libraries/User_Setup v1.h"  <arduino>/libraries/TFT_eSPI/User_Setup.h   # V1
cp "Libraries/User_Setup cyd.h" <arduino>/libraries/TFT_eSPI/User_Setup.h   # CYD
```

A stock `TFT_eSPI` targets a different panel and renders nothing. This is the
most common "my screen is blank" cause.

**2. Board selection is a compiler flag, not an edit.** `BoardConfig.h`
defaults to V2. Override it:

```bash
arduino-cli compile --fqbn esp32:esp32:esp32s3 \
  --build-property "compiler.cpp.extra_flags=-DBOARD_ESP32_DIV_V2" ESP32-DIV
# or -DBOARD_ESP32_DIV_V1, or -DBOARD_CYD
```

**3. Copies of libraries inside the sketch are not discovered.** `arduino-cli`
needs `--libraries ESP32-DIV/libraries` if you cloned the pins there. Without
it the build dies on the first `#include`.

## Pinned dependencies

[`ESP32-DIV/libraries.json`](https://github.com/deoviron3d/ESP32-DIV/blob/main/ESP32-DIV/libraries.json)
is the dependency manifest. `tools/audit_dependencies.py` checks it offline
against the APIs the sketch calls, and weekly against real upstream tags.

Four pins in the original manifest did not work; all four are documented in
`docs/BUILD.md`:

| Library | Problem | Correct pin |
|---|---|---|
| `PCF8574` | `mischianti/PCF8574` does not exist (404) | `xreef/PCF8574_library` 2.4.0 |
| `IRremote` | 3.x removed `IRrecv`/`decode_results`; the sketch includes `IRremoteESP8266.h`, which only `crankyoldgit/IRremoteESP8266` ships | that library, 2.8.6 |
| `ELECHOUSE_CC1101_SRC_DRV` | 2.5.7 causes the `bool spi` clash in issue #253 | 3.0.2 |
| `arduinoFFT` | 1.x only; 2.x changed the API | range pin + `FftCompat.h` |

## Compiling exactly what CI compiles

`.github/workflows/pages-deploy.yml` builds all three profiles. If your build
fails and CI's does not, compare against its matrix: FQBNs, flags, library
revisions and the `TFT_eSPI` setup file are all listed there.
