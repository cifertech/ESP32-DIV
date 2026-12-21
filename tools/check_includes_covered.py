#!/usr/bin/env python3
"""Check that every third-party header the sketch includes is accounted for.

The firmware includes libraries that libraries.json did not list at all. Four
were missing: IRremoteESP8266, Adafruit_PN532, ArduinoJson, and NimBLE's HID
header. The build would have failed on the first missing header, but nothing in
the repository noticed, because nothing compared the sketch's #include lines
against the dependency manifest.

Two failure modes are checked:

  1. An #include of a third-party header that no manifest entry accounts for.
     That is a missing dependency.

  2. An #include whose owning library is in the manifest but pinned to a
     different package. ir.cpp includes <IRremoteESP8266.h>, which only
     crankyoldgit/IRremoteESP8266 provides; Arduino-IRremote also ships
     IRrecv.h and IRsend.h, so the mistake surfaces as one missing header
     rather than "wrong library".

Usage:
    python3 tools/check_includes_covered.py
    python3 tools/check_includes_covered.py --self-test

Exit codes: 0 = covered, 1 = uncovered includes.
"""

from __future__ import annotations

import argparse
import json
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "ESP32-DIV"
MANIFEST = SRC / "libraries.json"

# Headers provided by the ESP32 Arduino core, not by any library.
CORE_HEADERS = {
    "Arduino.h", "EEPROM.h", "DNSServer.h", "ESPmDNS.h", "HardwareSerial.h",
    "Preferences.h", "SD.h", "SPI.h", "Update.h", "WebServer.h", "WiFi.h",
    "WiFiClientSecure.h", "Wire.h", "HTTPClient.h", "WiFiClient.h",
    "WiFiAP.h", "WiFiSTA.h", "WiFiScan.h", "WiFiGeneric.h", "FS.h",
    "SPIFFS.h", "esp_wifi.h", "esp_system.h", "esp_timer.h", "esp_pm.h",
    "esp_bt.h", "esp_bt_main.h", "esp_event.h", "esp_event_loop.h",
    "esp_gap_bt_api.h", "esp_wifi_types.h", "esp_arduino_version.h",
    "esp_random.h",
    "esp32-hal.h", "soc/soc.h", "driver/gpio.h", "driver/rtc_io.h",
    "lwip/etharp.h", "lwip/netif.h", "lwip/inet.h", "lwip/sockets.h", "mbedtls/base64.h",
    "errno.h", "fcntl.h", "unistd.h", "sys/socket.h", "sys/select.h", "netinet/in.h",
    "cstddef", "ctype.h", "stdarg.h", "type_traits",
    "soc/rtc_cntl_reg.h", "driver/rtc_io.h", "freertos/FreeRTOS.h",
    "freertos/task.h", "freertos/queue.h", "freertos/semphr.h", "freertos/portmacro.h",
    "tcpip_adapter.h",
    "nvs.h", "nvs_flash.h", "time.h", "math.h", "string.h", "stdio.h",
    "stdlib.h", "stdint.h", "stdbool.h", "stddef.h", "string", "vector",
    "algorithm", "functional", "map", "array", "memory", "new", "utility",
    "cstring", "cmath", "cstdint", "cstdlib", "cstdio",
}

# Headers that belong to this project, not to a library.
LOCAL_HEADERS = {
    "config.h", "shared.h", "wificonfig.h", "bleconfig.h", "Battery.h",
    "BleCompat.h", "BleDisplay.h", "BoardConfig.h", "FftCompat.h",
    "FuelGauge.h", "JammerChannels.h", "KeyboardUI.h", "SettingsStore.h",
    "TouchMap.h", "Touchscreen.h", "WifiHelpers.h", "ducky.h", "gps.h",
}

# Header -> the manifest entries that can provide it. A header may be provided
# by more than one library; in that case the entry must at least be one of them.
HEADER_OWNERS = {
    "TFT_eSPI.h": {"TFT_eSPI"},
    "PCF8574.h": {"PCF8574"},
    "XPT2046_Touchscreen.h": {"XPT2046_Touchscreen"},
    "RCSwitch.h": {"RCSwitch"},
    "RF24.h": {"RF24"},
    # RF24 ships nRF24L01.h, and config.h/bleconfig.h include it directly.
    "nRF24L01.h": {"RF24"},
    "arduinoFFT.h": {"arduinoFFT"},
    "ELECHOUSE_CC1101_SRC_DRV.h": {"ELECHOUSE_CC1101_SRC_DRV"},
    "NimBLEDevice.h": {"NimBLE-Arduino"},
    "NimBLEHIDDevice.h": {"NimBLE-Arduino", "NimBLE-Arduino-HID"},
    # The distinguishing header: Arduino-IRremote does NOT ship this.
    "IRremoteESP8266.h": {"IRremoteESP8266"},
    "IRrecv.h": {"IRremoteESP8266", "IRremote"},
    "IRsend.h": {"IRremoteESP8266", "IRremote"},
    "IRutils.h": {"IRremoteESP8266", "IRremote"},
    "Adafruit_PN532.h": {"Adafruit_PN532"},
    "ArduinoJson.h": {"ArduinoJson"},
}


def includes_in_source() -> set[tuple[str, bool]]:
    """Return (header, is_quoted) for every include in the sketch.

    Quoted includes are local to the sketch and cannot come from a library, so
    they are exempt. Angle-bracketed ones must be accounted for by the core or
    by a manifest entry.
    """
    found = set()
    for path in list(SRC.glob("*.cpp")) + list(SRC.glob("*.ino")) + list(SRC.glob("*.h")):
        text = path.read_text(encoding="utf-8", errors="replace")
        for m in re.finditer(
            r'^\s*#\s*include\s*([<"])([^>"]+)[>"]', text, re.M
        ):
            found.add((m.group(2), m.group(1) == '"'))
    return found


def manifest_names() -> set[str]:
    return {lib["name"] for lib in json.loads(MANIFEST.read_text())["libraries"]}


def check(includes, pinned: set[str]) -> list[str]:
    errors = []
    for inc, is_quoted in sorted(includes):
        if is_quoted:
            continue
        base = inc.split("/")[-1]
        if base in CORE_HEADERS or base in LOCAL_HEADERS or inc in CORE_HEADERS:
            continue
        owners = HEADER_OWNERS.get(base)
        if owners is None:
            # Unknown header: it is either a core header we did not enumerate or
            # an unlisted dependency. Report it rather than silently pass.
            errors.append(
                f"{inc}: no manifest entry claims this header. If it is a core "
                f"header add it to CORE_HEADERS; otherwise libraries.json is "
                f"missing a dependency."
            )
            continue
        if not (owners & pinned):
            errors.append(
                f"{inc}: provided by {sorted(owners)} but none of those are "
                f"pinned in libraries.json"
            )
    return errors


def self_test() -> int:
    failures = []

    # The exact bug that was present: ir.cpp includes IRremoteESP8266.h but the
    # manifest pinned Arduino-IRremote.
    errs = check({("IRremoteESP8266.h", False)}, {"IRremote"})
    if not errs:
        failures.append("did not flag IRremoteESP8266.h with only IRremote pinned")

    # A core header must not be reported.
    if check({("WiFi.h", False), ("Arduino.h", False)}, set()):
        failures.append("flagged core headers")

    # Local project header must not be reported.
    if check({("shared.h", True), ("config.h", True)}, set()):
        failures.append("flagged local headers")

    # Correctly pinned must pass.
    if check({("IRremoteESP8266.h", False)}, {"IRremoteESP8266"}):
        failures.append("flagged a correctly pinned library")

    # An entirely unknown header must be reported.
    if not check({("SomeUnknownLib.h", False)}, set()):
        failures.append("did not flag an unknown header")

    if failures:
        print("SELF-TEST FAILED:", file=sys.stderr)
        for f in failures:
            print("  " + f, file=sys.stderr)
        return 1
    print("OK: self-test passed (catches missing and misattributed libraries)")
    return 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args(argv)

    if args.self_test:
        return self_test()

    includes = includes_in_source()
    errors = check(includes, manifest_names())

    if errors:
        print(f"FAIL: {len(errors)} uncovered include(s)", file=sys.stderr)
        for e in errors:
            print("  " + e, file=sys.stderr)
        return 1

    print(f"OK: all third-party includes covered ({len(includes)} includes scanned)")
    return 0


if __name__ == "__main__":
    sys.exit(main())
