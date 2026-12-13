# ESP32-DIV Kilaz Edition — what could be taken, and what could not

[ICBizLabs/ESP32-DIV-KILAZ](https://github.com/ICBizLabs/ESP32-DIV-KILAZ) is a
redistribution of this project's upstream (CiferTech's ESP32-DIV) for ESP32-S3
V2 boards, advertising 87 features. It is popular enough to be worth looking at,
and this note records the outcome of looking: **one genuine bug fix came out of
it, and no code could be taken at all.**

## Why no code could be imported

The repository contains **no source code**. Its entire tree at `main` is:

```
README.md  index.html  manifest.json  manifest-v15.json
boot_app0.bin  bootloader.bin  partitions.bin
firmware.bin  firmware-v15.bin  esp32-div-sdcard.zip
```

There is not one `.c`, `.cpp`, `.h` or `.ino` file in any branch — checked
recursively, not by looking at the top level. It ships compiled images and a
web-flasher page. Whatever improvements it makes are inside `firmware.bin`.

That has two consequences, and the second is the serious one:

1. **There is nothing to port.** Importing would mean importing a binary blob.
2. **It cannot be audited.** Any claim the project makes — 87 features,
   auto-detection, "enhanced" anything — can only be checked by running it on
   hardware. The repository has no tests, no licence, and no build.

The licence question is therefore moot but worth stating: `license: null` on a
repository that includes no licence file means **all rights reserved**. Absent
an explicit grant, nobody may copy its contents. That applies to the `.bin`
files as much as to hypothetical source. It does not restrict studying
documented behaviour, which is what was done here.

## What was taken: the board-revision finding

The README documents a real difference between V2 board revisions:

| | V2.0 | V2.1 |
|---|---|---|
| PCF8574 address | 0x20 | 0x27 |
| I2C pins | default | 8 (SDA), 9 (SCL) |

This project already handled the first row: `utils.cpp` scans 0x20–0x27 since
the auto-detect change. The second row was a real defect here, and it is the
kind that hides:

> An address scan runs on whatever bus `Wire` already opened. Scanning more
> addresses on the wrong pins finds nothing, however far it scans.

Before this change, `initPcf8574Buttons()` called `Wire.begin()` with no
arguments, which selects the core's default I2C pins. On a board that wires the
expander to GPIO 8/9, the expander is unreachable and the device silently falls
back to touch-only mode. The address scan that looks like it should save you
cannot, because pins are resolved before addresses are ever tried.

### The fix

`ESP32-DIV/I2cBus.{h,cpp}` resolve the pin pair by policy:

1. An explicitly configured `PCF8574_I2C_SDA`/`SCL` pair is used **alone** —
   if someone states the pins, scanning others would be guessing over them.
2. Otherwise the board's candidate list is tried in order. V2 lists `{8,9}`
   then the core default.
3. **The core default is always appended if absent.** This is the part that
   matters for not breaking people: listing a new pair must not remove the pair
   every existing board works on.

The resolved pair is exposed via `getPcf8574Pins()` so the IP5306 fuel gauge —
which opens the bus itself before the expander has been probed — uses the same
pair instead of re-guessing. Without that, the gauge would read `N/A` on exactly
the boards this change was meant to fix.

Three ordering details that are easy to get wrong and were wrong in the first
draft of this change:

- `pcf.pinMode()` writes over I2C, so it must run **after** `begin()` succeeds,
  not before the bus is open. The original code got this right by ordering; the
  rewrite moved it and had to be moved back.
- State is **reset on entry**, so a retry cannot inherit an address that has
  since stopped answering.
- A failed probe leaves `Wire` on the last pin pair tried. That is harmless
  here because nothing else runs before the next `Wire.begin()`, but it is why
  the fuel gauge must not hardcode the default.

### What this is not

The 8/9 pair comes from KILAZ's README, not from hardware testing. It is
attempted *first* on V2 and falls back to the core default, so a board that does
not need it behaves exactly as before. Nobody has confirmed on a V2.1 that the
buttons now work. `tools/` cannot test this: it needs the board.

## What was deliberately not taken

- **The feature list.** Not because the features are unwanted, but because a
  README table is not an implementation. Adding "TPMS Decoder" to this
  repository's README without a decoder would be a false claim, and writing 87
  features from scratch is not a port.
- **The web installer.** It is a straightforward ESP Web Tools page. This
  project has its own (`docs/index.html`), built from this repository's HEAD by
  CI rather than from committed binaries, which is a stronger guarantee: the
  site can only ever serve code from a commit.
- **The SD card pack** (`.zip`, 2.6 MB). Contents unknown, no licence. Not
  imported.

## The broader pattern

Three firmware projects have now been evaluated:

| Project | Licence | Source available | Outcome |
|---|---|---|---|
| ESP32Marauder | MIT | yes | Ported twice: WiGLE channel bound, Fox Hunt logic |
| Bruce | AGPL-3.0 (+GPL-3.0 RF) | yes | Studied only; copying would relicense this project |
| KILAZ | none stated | **no** | One documented hardware finding; no code to take |

The ordering above is deliberate, and it is the point: a project with a clear
licence and readable source can contribute code; a project with no licence and
no source can contribute at most a bug report. Both outcomes are useful, but
they are not the same, and pretending otherwise is how projects acquire code
they cannot legally ship or diagnose.

## If KILAZ publishes source

Re-evaluate with the licence header first, as `MARAUDER-PORTING.md` says. The
interesting parts would be the Sub-GHz protocol decoders (POCSAG, TPMS, smart
meter) and the BLE threat signatures, all of which this project lacks. Note that
its README credits ProtoPirate (licence unclear), Flipper Zero (GPL-3.0) and
colonelpanichacks/flock-you, so the effective licence of a future source drop
may not be uniform across files. Check per file, not per repository.
