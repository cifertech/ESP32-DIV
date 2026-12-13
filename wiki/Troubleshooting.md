# Troubleshooting

## The board is not detected

1. Hold **BOOT**, tap **RESET**, release **BOOT** — this forces download mode.
2. Use a **data** cable. Charge-only USB cables are the most common cause.
3. Linux: check `dmesg` for `CP210x`/`CH34x`. Add yourself to `dialout`:
   `sudo usermod -aG dialout $USER` (then log out and in).
4. Windows: install the CP2102 driver; look for the COM port in Device Manager.

## Flashing succeeds but nothing appears on screen

Almost always the `TFT_eSPI` setup file. The library reads its pin map from
**inside its own folder**, not from the sketch:

```bash
cp "Libraries/User_Setup v2.h" <arduino>/libraries/TFT_eSPI/User_Setup.h
```

Check the copied file actually contains a driver define and a pin map:

```bash
grep -E '^#define [A-Z0-9_]+_DRIVER|^#define TFT_(MISO|MOSI|SCLK|CS|DC)' \
  <arduino>/libraries/TFT_eSPI/User_Setup.h
```

An empty or wrong file compiles cleanly and renders nothing.

## Boot loop after flashing

The partition table changed. Erase, then reflash:

```bash
esptool.py --chip esp32s3 erase_flash
esptool.py --chip esp32s3 --baud 921600 write_flash 0x0 ESP32-DIV-v2-v<version>.bin
```

After flashing, **press RESET** (or replug USB) — the board does not always
restart on its own.

## Touch is inaccurate or mirrored

Run **Settings → Touch Calibrate** after first boot. This firmware derives axis
*direction* during calibration; if the panel is dead it reports "Touch not
detected" rather than saving a constant range that would look calibrated and
never work.

## Battery shows N/A

Expected on boards where the IP5306 gauge does not answer. It is deliberately
`N/A` rather than a fabricated percentage. A `0%` reading was the old bug; if
you see `0%` you are running older firmware.

## The browser flasher shows no install button

Web Serial requires **Chrome or Edge on desktop** and a secure context
(`https://` or `localhost`). Safari and Firefox do not support it, and no
mobile browser does. The page hides the button rather than offering one that
cannot work.

## The browser flasher says the image is not on the site

The page fetches `firmware/build.json` and checks the image with a `HEAD`
request before offering it. If the site has not finished deploying, or the
deploy failed, there is genuinely no image — use a release asset instead.

## Radio features behave oddly / can't be trusted

Stated plainly: **radio behaviour has never been measured on hardware by this
fork.** Compile-verified is not the same as working. If a feature misbehaves,
that is useful information — please open an issue with the board revision,
the exact steps, and the serial output at 115200 baud.

## Where to report

[`deoviron3d/ESP32-DIV/issues`](https://github.com/deoviron3d/ESP32-DIV/issues).
For hardware, assembly and sourcing questions, the
[upstream project](https://github.com/cifertech/ESP32-DIV) has far more traffic
and is the better place to ask.
