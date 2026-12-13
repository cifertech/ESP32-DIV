# ESP32-DIV — this fork

A multi-band wireless toolkit for the ESP32-S3 and classic ESP32, with a
touchscreen UI. This wiki documents **this fork**
(`deoviron3d/ESP32-DIV`), which adds firmware fixes, a verified build and
release pipeline, a browser flasher, and companion tools on top of the
original project.

> **Upstream project.** This work derives from
> [`cifertech/ESP32-DIV`](https://github.com/cifertech/ESP32-DIV), MIT licensed,
> © CiferTech. Feature tutorials for the hardware itself are written from the
> upstream point of view and remain accurate for the hardware.

## Start here

| Page | What it covers |
|---|---|
| [Firmware-Upload](Firmware-Upload) | Flashing over USB, in the browser, from SD/OTA, or with `esptool` |
| [Building-from-source](Building-from-source) | Toolchain, pinned libraries, `TFT_eSPI` setup, board profiles |
| [This fork's changes](This-fork's-changes) | What is different from upstream, and why |
| [Releases](Releases) | Where the firmware comes from, and what was verified |
| [Troubleshooting](Troubleshooting) | Boot loops, blank screens, touch that does not respond |

## The one thing to know first

Every firmware image this fork publishes is **compiled from this repository's
`main` and verified before release**: the bootloader magic is checked at each
chip's real offset, the application image at `0x10000`, and the size is
sanity-checked. The site names the commit it serves.

**Nothing has been run on physical hardware by the maintainer of this fork.**
That is a real limitation, stated plainly, and it means a few fixes here are
compile-verified rather than device-verified. See
[This fork's changes](This-fork's-changes) for which is which.

## Boards

| Profile | Chip | Flash | TFT_eSPI setup |
|---|---|---|---|
| ESP32-DIV V2 | ESP32-S3 (OPI PSRAM) | 16 MB, `min_spiffs` | `User_Setup v2.h` |
| ESP32-DIV V1 | classic ESP32 | 16 MB, `min_spiffs` | `User_Setup v1.h` |
| CYD | classic ESP32 | 16 MB, `min_spiffs` | `User_Setup cyd.h` |

## Legal and ethical use

These are radios and they transmit. Deauthentication, jamming, beacon flooding
and cloning are illegal to use against networks you do not own or have written
permission to test, in most jurisdictions. The project exists for research,
education and defence — testing your own equipment and understanding what an
attacker would do. The licence grants you the code; it does not grant you
permission to interfere with anyone's spectrum.
