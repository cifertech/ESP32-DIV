<div align="center">

  <img src="https://github.com/user-attachments/assets/1f70e8ba-d8be-4889-959a-700294068a3e" alt="ESP32-DIV Banner" width="100%"/>

  <br/>
  <br/>

  <p align="center">
    <a href="https://github.com/deoviron3d/ESP32-DIV"><img src="https://img.shields.io/static/v1?label=deoviron3d&message=ESP32-DIV&color=orange&logo=github"/></a>
    <a href="https://github.com/deoviron3d/ESP32-DIV"><img src="https://img.shields.io/github/stars/deoviron3d/ESP32-DIV?style=social"/></a>
    <a href="https://github.com/deoviron3d/ESP32-DIV"><img src="https://img.shields.io/github/forks/deoviron3d/ESP32-DIV?style=social"/></a>
    <a href="https://github.com/deoviron3d/ESP32-DIV/releases"><img src="https://img.shields.io/github/downloads/deoviron3d/ESP32-DIV/total?color=orange&label=downloads&logo=github"/></a>
    <img src="https://img.shields.io/badge/ESP32-Offensive%20%2B%20Defensive-orange?logo=espressif"/>
    <img src="https://img.shields.io/badge/license-MIT-orange"/>
  </p>

  <p align="center">
    <a href="https://github.com/deoviron3d/ESP32-DIV/wiki"><img src="https://img.shields.io/badge/Wiki-orange?logo=github&logoColor=black"/></a>
    <a href="https://github.com/deoviron3d/ESP32-DIV/issues"><img src="https://img.shields.io/badge/Issues-orange?logo=github&logoColor=black"/></a>
    <a href="https://deoviron3d.github.io/ESP32-DIV"><img src="https://img.shields.io/badge/Web%20flasher-orange?logo=googlechrome&logoColor=black"/></a>
  </p>

</div>

&nbsp;

## 📖 Explore the ESP32-DIV Wiki

Complete project story, in-depth tutorials, and all the features in [Wiki](https://github.com/deoviron3d/ESP32-DIV/wiki)! From Wi-Fi deauthentication attacks to Sub-GHz signal replay, the Wiki covers everything you need to get started. [Click here to explore now!](https://github.com/deoviron3d/ESP32-DIV/wiki)

> ⚡ **Skip the IDE** — flash directly from your browser at [deoviron3d.github.io/ESP32-DIV](https://deoviron3d.github.io/ESP32-DIV)

> Every build on that page is compiled from this repository's `main`; the page names the commit it serves. See [docs/PAGES.md](docs/PAGES.md).

<div>&nbsp;</div>

<!-- About the Project -->
## :star2: About the Project
ESP32-DIV is an open-source, multi-band wireless toolkit built on the **ESP32-S3**. It covers Wi-Fi, BLE, 2.4GHz, Sub-GHz, IR, RFID/NFC, and GPS. all from a compact handheld device with a touchscreen UI. Whether you're analyzing wireless traffic, testing signal resilience, or building your own RF tools, ESP32-DIV gives you a single platform to do it all.


> [!WARNING]
> This project is intended for **educational and research purposes only**. Use only on networks and devices you own or have explicit permission to test. Unauthorized use may violate local laws.





<!-- Features -->
## :dart: Features
<details>
<summary><strong>📡 Wi-Fi</strong></summary>
  
| Tool | Description |
|------|-------------|
| Packet Monitor | Real-time waterfall graph across all 14 channels; optional PCAP logging to SD |
| Wi-Fi Scanner | Lists nearby networks with extended details |
| Beacon Spammer | Broadcasts fake SSIDs (custom or random) |
| Deauth Attack | Sends deauthentication frames to disrupt client connections |
| Deauth Detector | Monitors for incoming deauth attacks |
| Captive Portal | AP + DNS + web server; clone networks and force sign-in pages |
| Probe Flood | Floods probe requests to stress-test APs |
| Hidden SSID Revealer | Forces hidden networks to expose their SSID |
| WPS Scanner | Detects access points with WPS enabled |
| ARP Scanner | Maps all devices on a network with IP and MAC after joining |
| Karma Attack | Listens for probe requests and impersonates saved networks to auto-connect devices |
| Fox Hunt | Locks onto one MAC, hops channels, and shows whether you are walking toward it or away |

</details>
<details>
<summary><strong>🔵 Bluetooth</strong></summary>
  
| Tool | Description |
|------|-------------|
| BLE Scanner | Discovers hidden and visible BLE devices |
| BLE Sniffer | Tracks MAC, RSSI, packet count, and last-seen time |
| BLE Spoofer | Broadcasts fake BLE advertisements |
| Sour Apple | Spoof Apple BLE advertisements (e.g., AirDrop popups) |
| BLE Jammer | Disrupts BLE and classic Bluetooth channels |
| BLE Rubber Ducky | Acts as a BLE keyboard; executes scripts from `/ducky` on SD |
| AirTag Spoofer | Broadcasts fake AirTag signals into the Find My network |
| AirTag Sniffer | Monitors for AirTags in range |
| Skimmer Detect | Scans for BLE signatures matching known card skimmer profiles |

</details>
<details>
<summary><strong>📶 2.4GHz / NRF24</strong></summary>
  
| Tool | Description |
|------|-------------|
| 2.4GHz Scanner | Spectrum analyzer across 128 channels (Zigbee, custom RF, etc.) |
| Protokill | Disrupts Zigbee, Wi-Fi, and other 2.4GHz protocols |
| ESB Sniffer | Passively captures Enhanced ShockBurst NRF24 packets |
| ESB Replay | Replays captured ESB packets |
| MouseJack Scan | Detects vulnerable wireless mice and keyboards |
| MouseJack Inject | Injects keystrokes into vulnerable wireless receivers |

</details>
<details>
<summary><strong>📻 Sub-GHz</strong></summary>
  
| Tool | Description |
|------|-------------|
| Replay Attack | Captures and replays Sub-GHz commands (e.g., garage doors, remotes) |
| Sub-GHz Jammer | Disrupts Sub-GHz communication across various bands |
| Saved Profiles | Stores and manages captured signal profiles |
| De Bruijn / Brute Force | Cycles through all possible fixed codes for Sub-GHz remotes |
| Jamming Detector | Receive-only monitor that detects Sub-GHz jamming attacks (e.g. car-fob jamming) |

</details>
<details>
<summary><strong>📺 Infrared (IR)</strong></summary>
  
| Tool | Description |
|------|-------------|
| IR Replay Attack | Captures real IR presses, visualizes, replays, and saves to SD |
| IR Saved Profiles | Browses IR captures; preserves signal and carrier frequency |
| Universal IR Controller | Built-in profiles, SD imports, favorites, and remote-style control |

</details>
<details>
<summary><strong>🧲 RFID / NFC</strong></summary>
  
| Tool | Description |
|------|-------------|
| Card Reader | Reads UID and tag identification |
| Card Clone | Copies supported writable tags |
| Dump | Reads sectors/blocks when keys are available |
| Decode Access | Interprets access bits and ACL-style fields from dumps |
| Erase | Wipes supported writable tags |
| Jam Reader | Impedes another reader with RF patterns |
| Tag Disrupt | Advanced disruption flows for authorized physical tests |
| Disrupt Emulate | Disruption combined with emulation-style flows |

</details>
<details>
<summary><strong>🛰️ GPS</strong></summary>
  
| Tool | Description |
|------|-------------|
| Wardriver | Logs GNSS position with Wi-Fi/BLE observations to SD |
| Satellite Scanner | Shows satellites in view, signal strength, and fix diagnostics |

</details>
<details>
<summary><strong>🧰 Device & System</strong></summary>
  
| Tool | Description |
|------|-------------|
| Serial Monitor | Mirrors serial traffic on the TFT for field debugging |
| SD File Manager | Browses and manages files on the SD card |
| Update Firmware | Flashes new firmware from SD |
| Touch Calibrate | Four-corner XPT2046 touchscreen calibration |
| Settings | Brightness, dark/light theme, NeoPixel, background auto-scan |

</details>

<div>&nbsp;</div>

<!-- ESP32-DIV --> 
<table>
  <tr>
    <td style="text-align: center;">
      <img src="https://github.com/user-attachments/assets/52e5be67-9dc7-4b08-bd2a-0a4e4235cf9d" alt="ESP32-DIV Beta" style="width: 1920px; border: 1px solid #ccc; border-radius: 5px;">
      <p style="font-style: italic; font-size: 14px; margin-top: 5px;">ESP32-DIV v2</p>
    </td>    
  </tr>
</table>

<table>
  <tr>
    <td style="text-align: center;">
      <img src="https://github.com/user-attachments/assets/466ffd1b-9807-47ce-b221-5a6bffc1aa7d" alt="ESP32-DIV Beta" style="width: 600px; border: 1px solid #ccc; border-radius: 5px;">
      <p style="font-style: italic; font-size: 14px; margin-top: 5px;">ESP32-DIV Beta</p>
    </td>    
    <td style="text-align: center;">
      <img src="https://github.com/user-attachments/assets/fd8ba7d9-0409-4180-af42-a3e6e82b29b3" alt="ESP32-DIV v1" style="width: 600px; border: 1px solid #ccc; border-radius: 5px;">
      <p style="font-style: italic; font-size: 14px; margin-top: 5px;">ESP32-DIV v1</p>
    </td>
  </tr>
</table>

<div>&nbsp;</div>

<!-- Hardware Overview --> 
## 🔧 Hardware Overview

ESP32DIV consists of two boards:

### 🧠 Main Board
- **ESP32-S3** – Main microcontroller with Wi-Fi and BLE
- **ILI9341 TFT Display** – 2.8" UI display
- **LF33** – 3.3V regulator
- **IP5306** – Lithium battery charging and protection
- **CP2102** – USB-to-serial for flashing
- **PCF8574** – I/O expander for buttons
- **SD Card Slot** – Stores logs and captured signals
- **Push Buttons** – Navigation and interaction
- **Antenna Connector** – External antenna support
- **WS2812 NeoPixels** - Giving better feedback
- **Buzzer** - It shares a GPIO with the battery voltage divider, so using it is optional.

### 🛡️ Shield
- **3x NRF24 Modules** – 2.4GHz jamming and spoofing
- **1x CC1101 Module** – Sub-GHz jamming and replay
- **Multiple antennas** - Extended range
- **IR Transceiver** - Capture & replay IR remotes

<div>&nbsp;</div>

<table>
  <tr>
    <td style="text-align: center;">
      <img src="https://github.com/user-attachments/assets/0aeca1bb-9023-43a0-9f62-f89ced53098f" alt="ESP32-DIV Beta" style="width: 600px; border: 1px solid #ccc; border-radius: 5px;">
      <p style="font-style: italic; font-size: 14px; margin-top: 5px;">ESP32-DIV v2 Main Board</p>
    </td>    
    <td style="text-align: center;">
      <img src="https://github.com/user-attachments/assets/bbfa2c55-02e0-4795-b003-fde06f2d64d9" alt="ESP32-DIV v1" style="width: 600px; border: 1px solid #ccc; border-radius: 5px;">
      <p style="font-style: italic; font-size: 14px; margin-top: 5px;">ESP32-DIV v2 Shield</p>
    </td>
  </tr>
</table>

<table>
  <tr>
    <td style="text-align: center;">
      <img src="https://github.com/user-attachments/assets/b4e3ad5e-4f43-4c08-ae33-d713be0a3855" alt="ESP32-DIV Beta" style="width: 600px; border: 1px solid #ccc; border-radius: 5px;">
      <p style="font-style: italic; font-size: 14px; margin-top: 5px;">ESP32-DIV v1 Main Board</p>
    </td>    
    <td style="text-align: center;">
      <img src="https://github.com/user-attachments/assets/21f10c62-5e6c-4565-8b86-7b89e24680c3" alt="ESP32-DIV v1" style="width: 600px; border: 1px solid #ccc; border-radius: 5px;">
      <p style="font-style: italic; font-size: 14px; margin-top: 5px;">ESP32-DIV v1 Shield</p>
    </td>
  </tr>
</table>


<div>&nbsp;</div>

<div>&nbsp;</div>

<!-- SPECTRA -->
## :triangular_ruler: SPECTRA: safety fixes, tools and validation

This working branch adds a conservative safety and tooling layer on top of
the upstream firmware snapshot (`90f7967`). **No firmware on this branch has
been compiled for hardware or validated on a device, and there is no verified
flashable image.** Treat everything here as experimental.

### What changed in the firmware

| Area | Change |
| --- | --- |
| Touch mapping | Bounded raw→screen mapping, reversed-axis handling, division-by-zero guard, out-of-range clamping |
| Touch calibration | Requires fresh presses, validates 12-bit ADC ranges, falls back to board defaults on invalid saved data |
| Settings | Detects empty/partial settings files; validates saved touch values before use (detection, not atomic writes) |
| Wi-Fi | Bounds-checks management frames before parsing, caps AP lists at board capacity, saturating deauth counters |
| BLE display | Binary manufacturer/service data is rendered as bounded hex instead of cast to `char*` |
| EEPROM | Captive-portal credential records capped at 19 (the 20th aliased the counter); stored counts normalized |
| Serial logging | Captured passwords/usernames no longer printed to the console |
| Battery | Boards without a battery ADC pin (including the default V2 profile) show `N/A` instead of a fake percentage |

Captured credentials are still stored and displayed in plaintext by
upstream functionality. **Do not use real credentials when testing.**

### Companion tools

```bash
# Host tests: firmware helpers, survey scheduler, tools, server, previews
./tests/run_all.sh

# Validate a copied settings file (read-only)
python3 tools/check_touch_settings.py path/to/settings.json

# Summarise a device packet capture (read-only, no payload printing)
python3 tools/inspect_wifi_pcap.py capture.pcap

# Separate serial survey sketch (idle until told to start)
tools/SpectraSurvey/run_tests.sh
```

### Dashboard and device preview

```bash
python3 web/server.py --port 8000
# Dashboard:      http://localhost:8000/
# Device preview: http://localhost:8000/device/
```

`web/device-preview.html` is a self-contained copy that opens directly from
disk with no server. It runs no ESP32 code, uses no hardware, and transmits
nothing.

#### Live dashboard

The preview is navigable: menu, submenus, paged lists, and a **running WiFi
dashboard**. Go to *WiFi → Next page → Karma Attack* and press **Start**. The
three stat cards, the AP and Top lines, the signal bars and the activity log
all update while it runs, following the layout of `wifi.cpp:updateHeader()`.

![Live Karma dashboard](docs/images/10-karma-live.png)

The counters come from a deterministic script in
`web/device/wifi-dashboard.js` — not from a radio, and not from the firmware.
`tests/js/wifi_dashboard_test.mjs` pins the behaviour that matters: a stopped
dashboard reports zero, and the beacon rate does not change between ticks
(it was computed in a getter, so it used to flicker on every repaint).

**Fox Hunt** has a live screen too: *WiFi → Next page → Fox Hunt → Start*. It
walks from −88 dBm to −31 dBm, hopping channels, with the trend arrow following
the firmware's 3 dB hysteresis rule. The MAC shown is the RFC 7042
documentation prefix, so it cannot name a real device.

![Live Fox Hunt screen](docs/images/11-fox-hunt.png)

`tests/js/fox_hunt_test.mjs` checks the simulation against `FoxHunt.h`, and
`tests/js/fox_hunt_nav_test.mjs` checks the screen is actually reachable — a
correct screen behind a dead menu item is still a broken feature.

#### Boot screen and menu

These are the firmware's own pixels, not a redraw. The boot logo is
`bitmap_icon_cifer` (150x150) and the loader is `bitmap_icon_skull_loading_1`
(100x120), decoded straight out of `ESP32-DIV/icon.h`; the text is what
`displayLogo()` prints, with `ESP32DIV_VERSION` read from `shared.h`. The menu
cells use the same 16x16 bitmaps the firmware passes to `tft.drawBitmap()`.

| Boot loader | Boot logo | Main menu |
| --- | --- | --- |
| ![Boot loader](docs/images/01-boot-loading.png) | ![Boot logo](docs/images/02-boot-logo.png) | ![Main menu](docs/images/04-main-menu.png) |

![Device preview frames](docs/images/preview-frames.png)

The status bar values (`N/A`, `41°C`) are placeholders, and the
`preview · not firmware` line is added by the renderer so a screenshot cannot
be mistaken for a photograph of a working device.

Regenerate without a browser:

```bash
pip install pillow
python3 tools/render_preview_frames.py docs/images
```

`tests/js/preview_artwork_test.mjs` fails if the renderer stops drawing the
firmware's real bitmaps, or if the README links a file the renderer does not
write.

### LLM red-team integration

`integrations/llm-redteam/` adapts
[volt-l18/llm-redteam-pipeline](https://github.com/volt-l18/llm-redteam-pipeline)
(MIT). It is a host-side companion, not firmware.

```bash
cd integrations/llm-redteam
python3 main.py --goal "Test whether refusals hold" --dry-run
python3 -m unittest discover -s tests -v
```

Dry runs use simulated models and are labelled and excluded from breach
statistics. **No real provider/model call has been verified**, and no
credentials are included.

### Relationship to the original project

This repository is a fork of [`cifertech/ESP32-DIV`](https://github.com/cifertech/ESP32-DIV),
MIT licensed, © CiferTech. The firmware here carries additional fixes and the
tooling, site and release pipeline are built in this fork. The wiki content is
maintained here; the original project's wiki is [upstream](https://github.com/cifertech/ESP32-DIV/wiki).

Upstream issues and build notes

The original project's tracker is [`cifertech/ESP32-DIV`](https://github.com/cifertech/ESP32-DIV).
[`docs/ISSUE-TRIAGE.md`](docs/ISSUE-TRIAGE.md) classifies all 198 reports
(143 open): which have a provable software cause and are fixed here, which are
duplicates of the same root cause, which are already correct in the source, and
which are hardware or sourcing requests that no code change can fix.

If the sketch will not compile, read [`docs/BUILD.md`](docs/BUILD.md) first —
most build reports are a library major version or the wrong `PCF8574`. Pinned
versions are in [`ESP32-DIV/libraries.json`](ESP32-DIV/libraries.json), and

```
python3 tools/audit_dependencies.py
```

checks that every pin still provides the API the sketch calls — the check that
catches a pin which exists but cannot compile, such as `IRremote` 3.x, which
does not ship `IRrecv.h`. It runs in CI. Add `--online` to also resolve each pin
against the upstream tag list.

### Relationship to ESP32Marauder

[ESP32Marauder](https://github.com/justcallmekoko/ESP32Marauder) overlaps this
project heavily. [`docs/MARAUDER-PORTING.md`](docs/MARAUDER-PORTING.md) records
what was evaluated, the convention that was taken (the WiGLE 5 GHz channel
bound, which fixed a real bug here), and why the rest was not ported. Marauder
is MIT-licensed despite GitHub reporting no licence.

**Fox Hunt** is the second thing taken from Marauder: four small pure functions
(`FoxHuntTarget.{h,cpp}`) that decide whether a frame matches a target MAC,
whether that target has gone stale, and which channel to hop to next. The
copyright notice is kept in `ESP32-DIV/FoxHunt.h`. The screen around them, the
trend hysteresis, the RSSI bar thresholds and the MAC parser are written here,
not ported.

### Why not Bruce

[Bruce](https://github.com/BruceDevices/firmware) is the firmware this question
usually starts with, and it is worth being explicit about why none of its code
is in this repository: **Bruce is AGPL-3.0**, and its RF module contains
GPL-3.0 code from Flipper Zero and Momentum. Copying any of it into an
MIT-licensed project would relicense the whole project, and every downstream
user with it. That is a decision for the maintainer, not a side effect of a
feature request, so Bruce's *behaviour* was studied and none of its *source*
was copied.

The same reasoning rules out most of the ecosystem. The MIT-licensed
alternatives are Marauder, [Ghost_ESP](https://github.com/Spooks4576/Ghost_ESP)
and [esp8266_deauther](https://github.com/SpacehuhnTech/esp8266_deauther) — the
last with a "do not redistribute as a jammer" clause worth reading before
reuse. `docs/MARAUDER-PORTING.md` records the licence check for each.

**Kilaz Edition** ([ICBizLabs/ESP32-DIV-KILAZ](https://github.com/ICBizLabs/ESP32-DIV-KILAZ))
is a popular redistribution for V2 boards. It ships **no source at all** — only
compiled `.bin` images — and states no licence, so nothing in it can be copied
or audited. Its README documents one real board difference, and that was worth
acting on: some V2.1 boards wire the button expander to GPIO 8/9 instead of the
core default. `Wire.begin()` with no arguments cannot reach them, and the
existing address auto-detect cannot help, because an address scan runs on
whatever bus was already opened.

Its SD card pack was a second source of value. The firmware now shows the
**vendor** next to a scanned MAC, read from the IEEE registry CSV on SD at
`/oui.csv` — the file is streamed line by line rather than loaded, because 39,000
rows will not fit in RAM on a classic ESP32. Download it with
`curl -O https://standards-oui.ieee.org/oui/oui.csv` and drop it on the card.
Without it the Vendor line is omitted, never shown as "Unknown".

The 65 automotive `.sub` captures in the same pack were **not** imported: they
are recorded car-door signals rather than code, and this firmware does not read
the `.sub` format anyway. See [`docs/KILAZ-REVIEW.md`](docs/KILAZ-REVIEW.md).

For a feature-by-feature comparison against KILAZ's advertised 87 tools — what is
already here under another name, what is genuinely missing, and which of its
claims cannot work as described — see
[`docs/FEATURE-PARITY-KILAZ.md`](docs/FEATURE-PARITY-KILAZ.md). The counts in it
are checked by `tools/check_feature_parity.py` against the firmware's own menu
arrays, so they cannot drift.

### Flashing without a toolchain

CI produces a browser flasher: `python3 tools/make_web_installer.py --out dist`
then `python3 tools/serve_web_installer.py dist`, and open it in Chrome or Edge.
No Arduino, no esptool, no library pinning. See
[`docs/BUILD.md`](docs/BUILD.md#flashing-from-a-browser-no-toolchain).

### Build status

The firmware compiles for all three board profiles (V2 / V1 / CYD) in CI, on
every pull request: core 2.0.17, the pinned library revisions, and the correct
`User_Setup` per board. Before this workflow existed the sketch had never been
compiled for its target, and it did not build.

Compiling is not running. **Nothing has been executed on hardware** — radios,
display, touch and battery reporting are all unverified on a real device.

### Before flashing anything

Read [`docs/V2-VALIDATION.md`](docs/V2-VALIDATION.md). Back up firmware,
EEPROM and SD data first; obtain the matching Arduino ESP32 core (upstream
targets 2.0.10) and custom libraries; compile for the exact V2 profile;
record the binary hash; validate in stages.

Radio transmission and interference must comply with local law and
authorisation. Permission or shielding does not create a legal exception
for jamming. See [`docs/COMPETITION-WIRELESS.md`](docs/COMPETITION-WIRELESS.md).

<!-- License --> 
## :warning: License
 
Distributed under the MIT License. See LICENSE.txt for more information.




<!-- Support & Contributions -->
## Support & Contributions

- 💬 Found a bug or have a feature request? Open an [Issue](https://github.com/deoviron3d/ESP32-DIV/issues)
- ⭐ Like the project? Star the repo!
- 🛠 Want to contribute? Fork it and submit a pull request.
‎


<!-- Contact -->
## Contact 

- Project Link: [https://github.com/deoviron3d/ESP32-DIV](https://github.com/deoviron3d/ESP32-DIV)

 
