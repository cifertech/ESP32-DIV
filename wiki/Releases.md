# Releases

Firmware downloads: **https://github.com/deoviron3d/ESP32-DIV/releases**

## How a release is made

Releases are not tagged by hand. A release can only be cut from a **successful
site deploy**, which means the image was compiled from a specific commit on
`main`, merged into a single flashable file, and checked:

| Check | Why it exists |
|---|---|
| Bootloader magic `0xE9` at the chip's real offset (`0x0` on S3, `0x1000` on ESP32) | esptool exiting 0 only proves it wrote a file, not that the file is firmware |
| Application image present at `0x10000` | catches a truncated merge |
| Size within 400 KB – 16 MB | catches an empty or absurd output |
| Re-verified again in the release job | the release job's only input is a downloaded artifact |

The site serves the *same bytes* that are released. If they ever diverge, the
release job fails rather than publishing something older.

## Asset names

| Board | File |
|---|---|
| ESP32-DIV V2 (ESP32-S3) | `ESP32-DIV-v2-v<version>.bin` |
| ESP32-DIV V1 (ESP32) | `ESP32-DIV-v1-v<version>.bin` |
| CYD (ESP32) | `ESP32-DIV-cyd-v<version>.bin` |

Each is a **merged image at offset 0** — bootloader, partition table and
application in one file. The hyphenated shape matters: the desktop flasher
infers the chip from the name (`-v2-` → ESP32-S3, `-v1-`/`-cyd-` → ESP32).

## Why a rebuild gets a different tag

If `v1.7.2` is already published, a new build of the same source version is
released as `v1.7.2-build.<sha>`. GitHub release assets are cached by CDNs and
by the flasher; two different binaries under one tag is how "download latest"
silently becomes the wrong firmware.

## Version string in the firmware

The page badge and the `build.json` version both derive from
`ESP32DIV_VERSION` in `ESP32-DIV/shared.h`, plus `-dev.<sha>` for an untagged
build. A build is never presented as a tagged release it is not.
