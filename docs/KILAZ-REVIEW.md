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
- **The SD card pack** (`.zip`, 2.6 MB). Inventoried below; not imported.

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


## The SD card pack, in detail

The pack is the one part of KILAZ with real, inspectable content. It holds
exactly three things:

| Item | Size | What it is |
|---|---|---|
| `oui.csv` | 3.6 MB | IEEE MAC registry export, 38,851 MA-L rows |
| `oui.bin` | 932 KB | A pre-built form of the same data for the vendor's own firmware |
| `subghz/Automotive/` | 65 files | Flipper-format `.sub` captures of car key fobs |

### `oui.csv` — acted on

This is IEEE registration-authority data, not KILAZ's work: KILAZ downloaded it
from `standards-oui.ieee.org`, as its own credits say. IEEE publishes it for
exactly this use.

It is **not copied into this repository**, for two reasons that have nothing to
do with KILAZ: 3.6 MB of data that changes quarterly does not belong in git, and
redistributing a registry snapshot carries IEEE's terms rather than this
project's. Instead the firmware reads it from the SD card at `/oui.csv`.

What *was* taken is the idea and the format knowledge: that a vendor lookup is
worth having in the scan detail screen, that the file is 38k rows and must be
streamed rather than loaded, and that the name column contains commas inside
quotes. All of that is verified against the real file by
`tools/check_oui_parser.py`, which parses all 38,851 rows and cross-checks the
count against an independent Python field-splitter.

Anyone can obtain the same file:

```
curl -O https://standards-oui.ieee.org/oui/oui.csv
# copy to the SD card root as /oui.csv
```

Without it the firmware omits the Vendor line entirely rather than printing
"Unknown", so the screen never claims a lookup that did not run.

### `oui.bin` — not used

A vendor-specific binary. Its header (`OUIB`, then a count) is a custom format
with no documentation and no licence. Reading someone's undocumented binary
format to save CSV parsing is not worth the reverse-engineering or the licence
question; the CSV works and is auditable. Left alone.

### `subghz/Automotive/` — deliberately not imported

65 `.sub` files covering 12 brands, each a 25-block RAW capture of a key fob
button press, labelled with the button mapping (`l` lock, `u` unlock, `rs`
remote start, `t` trunk, `p` panic). The pack's own README says "for Research
Purposes Only".

These are **not firmware**. Adding them to this repository would mean shipping a
library of recorded car-door signals, which is a different act from shipping
code: it is a collection of specific working credentials for specific vehicles,
not a capability. It would also be redistributing data of unstated provenance —
captures whose copyright nobody has asserted and whose legality varies by
jurisdiction.

Worth being precise about what this firmware would even do with them: it does
**not** read Flipper `.sub` files. SubGHz `Saved Profile` works from its own
format — `/subghz/profiles_current.bin` plus numbered archives — so the captures
in this pack are not loadable here today. Importing them would mean writing a
`.sub` reader first, which is a separate piece of work and not what "extract the
tools" asked for.

Anyone who wants these captures can put them on their own card and use them with
a tool that reads the format. The repository does not need to be the
distribution channel, and `docs/COMPETITION-WIRELESS.md` already explains why
transmitting them is the operator's responsibility.

If `.sub` import is wanted later, it is a small, well-specified reader:
`Frequency:`, `Preset:`, `Protocol: RAW`, then `RAW_Data:` lines of alternating
signed microsecond durations. It belongs in `subghz.cpp` next to the existing
profile loader, with host tests on the parser, and it needs no data from KILAZ —
only the format, which Flipper documents publicly.
