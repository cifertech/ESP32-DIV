#!/usr/bin/env python3
"""Check that the fix for upstream issue #259 is still in place.

Issue #259: the nRF24 jammer tables in bluetooth.cpp held the *protocol's*
channel numbers instead of RF_CH values (centre = 2400 + n MHz). WiFi 1..12 is
2401..2412 MHz and Zigbee 11/15/20/25 is 2411..2425 MHz, so most of the band was
never touched. The Bluetooth table also contained RF_CH 0 and 1, below the
2402 MHz band start.

This script parses the real tables out of ESP32-DIV/bluetooth.cpp and asserts
every entry is a legal, in-band RF_CH. Exit 0 when clean.
"""

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "ESP32-DIV" / "bluetooth.cpp"

# ISM band is 2400..2483.5 MHz, but Bluetooth advertising stops at 2480 MHz.
# Staying at or below RF_CH 80 keeps every table inside the band.
MAX_RF_CH = 80
# Bluetooth's lowest channel is 2402 MHz = RF_CH 2.
BT_MIN_RF_CH = 2

# name -> (min allowed, human description)
TABLES = {
    "bluetooth_channels": (BT_MIN_RF_CH, "Bluetooth band starts at 2402 MHz"),
    "WiFi_channels": (12, "WiFi ch1 is 2412 MHz = RF_CH 12"),
    "zigbee_channels": (5, "Zigbee ch11 is 2405 MHz = RF_CH 5"),
    "ble_channels": (2, "BLE advertising starts at 2402 MHz"),
    "usbWireless_channels": (0, ""),
    "videoTransmitter_channels": (0, ""),
    "rc_channels": (0, ""),
    "nrf24_channels": (0, ""),
    "channelGroup1": (2, "BLE advertising band"),
    "channelGroup2": (2, "BLE advertising band"),
    "channelGroup3": (2, "BLE advertising band"),
    "kHopChannels": (2, "Bluetooth band"),
    "kRpHopChannels": (2, "Bluetooth band"),
}

PATTERN = re.compile(
    r"^\s*(?:static\s+)?(?:const\s+)?(?:const\s+)?"
    r"(?:byte|int|uint8_t)\s+"
    r"(?P<name>\w+)\s*\[\s*\]\s*=\s*\{(?P<body>[^}]*)\}",
    re.MULTILINE,
)


def parse_tables(text):
    found = {}
    for m in PATTERN.finditer(text):
        name = m.group("name")
        if name not in TABLES:
            continue
        values = [int(v, 0) for v in re.findall(r"-?\d+", m.group("body"))]
        found.setdefault(name, []).append((values, text[: m.start()].count("\n") + 1))
    return found


def main():
    if not SRC.exists():
        print(f"FAIL: {SRC} not found", file=sys.stderr)
        return 1
    text = SRC.read_text(encoding="utf-8")
    found = parse_tables(text)

    failures = []
    checked = 0

    for name, (min_ch, why) in TABLES.items():
        entries = found.get(name)
        if not entries:
            failures.append(f"{name}: table not found in bluetooth.cpp")
            continue
        for values, line in entries:
            checked += 1
            if not values:
                failures.append(f"{name} (line {line}): empty table")
                continue
            for v in values:
                if v > MAX_RF_CH:
                    failures.append(
                        f"{name} (line {line}): RF_CH {v} = {2400 + v} MHz is "
                        f"above {2400 + MAX_RF_CH} MHz"
                    )
                if v < min_ch:
                    failures.append(
                        f"{name} (line {line}): RF_CH {v} = {2400 + v} MHz "
                        f"below the legal minimum {min_ch} ({why})"
                    )

    # Guard against the specific regression: protocol channel numbers creeping
    # back into the WiFi or Zigbee tables.
    for name in ("WiFi_channels", "zigbee_channels"):
        for values, line in found.get(name, []):
            if values and max(values) <= 26:
                failures.append(
                    f"{name} (line {line}): values {values} look like protocol "
                    f"channel numbers, not RF_CH (issue #259)"
                )

    if failures:
        print("FAIL: jammer channel tables are out of band", file=sys.stderr)
        for f in failures:
            print("  " + f, file=sys.stderr)
        return 1

    print(f"OK: {checked} jammer/channel tables in band (max RF_CH {MAX_RF_CH})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
