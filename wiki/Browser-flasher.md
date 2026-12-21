# The browser flasher

**https://deoviron3d.github.io/ESP32-DIV/**

Flashes an ESP32-DIV over USB from Chrome or Edge, with no toolchain installed.
It uses [ESP Web Tools](https://esphome.github.io/esp-web-tools/) over the Web
Serial API.

## Requirements

| Requirement | Why |
|---|---|
| Chrome or Edge, on desktop | Web Serial; no Safari, Firefox or mobile support |
| A secure context | `https://` (the live site) or `localhost`; `file://` is not |
| A data-capable USB cable | charge-only cables enumerate but do not flash |

## What the page tells you before you flash

- **Which build is being served.** The badge reads `this clone · v<version>-dev.<sha>`
  and is populated from `firmware/build.json`, written by the build that made
  the image. If there is no badge, the images are not this repository's.
- **Whether the image is actually present.** A `HEAD` request runs before the
  install button appears. The page hides the button rather than offering a
  flash that would 404 halfway through.
- **Which repository it belongs to.** Star counts, release links and the wiki
  link all resolve from `fork.json`, not from a hardcoded URL.

## How the image is chosen

`docs/firmware-source.js` decides, per board:

| Condition | Result |
|---|---|
| `firmware/build.json` exists | `firmware/esp32-div-<board>-merged.bin`, labelled with the commit |
| No `build.json` (upstream-style site) | `firmware/ESP32-DIV-<board>-v<version>-merged.bin` |

Both paths build the ESP Web Tools manifest through the same function, so a
merged image is described identically either way: one part, offset `0`.

## Flashing a blank chip

The installer writes bootloader, partition table and application in one pass.
Choose **Erase device** when prompted for a first install or after switching
firmware families. If the device boot-loops afterwards, erase and reflash once
over USB.

## Nothing here is a hardware test

The page installs an image whose *structure* has been verified. It does not
prove the radios, display, touch or battery gauge work on your board. See
[This fork's changes](This-fork's-changes).
