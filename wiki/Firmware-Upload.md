# Uploading firmware

Four ways, easiest first. All of them flash the **same verified image** built
from this repository.

## Method 1 — the browser flasher (no toolchain)

Open **https://deoviron3d.github.io/ESP32-DIV/**, go to *Flash*, pick your board
and click **Install firmware**.

- Requires **Chrome or Edge on desktop**. Web Serial is not available in Safari
  or Firefox, and not on mobile.
- Requires a secure context: the `https://` page qualifies. A local copy served
  from `localhost` also works; opening the HTML from disk does not.
- The page fetches `firmware/build.json` and displays the commit the served
  firmware was built from. If that badge is missing, the images are not from
  this repository's build — do not flash them.

## Method 2 — a release asset with `esptool`

Each release asset is a **merged image**: bootloader, partition table and
application in one file, starting at offset 0.

```bash
# V2 (ESP32-S3)
esptool.py --chip esp32s3 --baud 921600 write_flash 0x0 ESP32-DIV-v2-v<version>.bin

# V1 and CYD (classic ESP32)
esptool.py --chip esp32 --baud 921600 write_flash 0x0 ESP32-DIV-v1-v<version>.bin
esptool.py --chip esp32 --baud 921600 write_flash 0x0 ESP32-DIV-cyd-v<version>.bin
```

Releases are listed at
[`deoviron3d/ESP32-DIV/releases`](https://github.com/deoviron3d/ESP32-DIV/releases).

If the board is not detected: hold **BOOT**, tap **RESET**, release **BOOT**,
then run the command. Use a data cable, not a charge-only one.

## Method 3 — the desktop flasher

```bash
cd tools/esp32-div-flasher
pip install -r requirements.txt
python flash_div.py
```

Windows: double-click `ESP32-DIV-Flasher.bat`.

The tool reads the repository it downloads from out of `fork.json` at the
repository root, so in this fork it fetches **this fork's** releases, not
upstream's.

## Method 4 — SD card / OTA

For updating a device that already runs this firmware, no PC required: put the
`.bin` on the SD card and use the on-device update flow. This is the method
that most often goes wrong after a partition-table change — if the device
boot-loops afterwards, erase and reflash over USB once.

## What "merged image" means

`esptool.py write_flash 0x0` writes one file at offset 0. The file already
contains:

| Offset | Contents |
|---|---|
| `0x0` (S3) / `0x1000` (ESP32) | bootloader |
| `0x8000` | partition table |
| `0x10000` | application |

That is why there is no second `.partitions` file to supply. If you have an
Arduino export instead (separate `*.bootloader.bin`, `*.partitions.bin`,
`*.ino.bin`), those must be flashed at their own offsets — the desktop flasher
handles that layout too.
