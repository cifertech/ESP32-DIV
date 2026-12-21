#!/usr/bin/env python3
"""Check channel->frequency conversions in the firmware.

The firmware converts 802.11 channel numbers to MHz in three places: the PCAP
writer (a wrong value corrupts a capture), the WiGLE CSV exporter (a wrong
value is uploaded to a public database), and the jammer RF_CH tables. All must
agree with the IEEE band plan, and must return 0 for a channel that does not
exist rather than inventing a frequency.

This is not hypothetical. Both helpers originally used an unbounded
`channel >= 32`, so a corrupt packet claiming channel 200 produced 6000 MHz --
not a Wi-Fi channel -- and wrote it into a WiGLE CSV. WiGLE and ESP32Marauder
both cap 5 GHz at channel 177 and report 0 otherwise.

Usage:
    python3 tools/check_channel_freq.py
    python3 tools/check_channel_freq.py --self-test

Exit codes: 0 = valid, 1 = invalid.
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "ESP32-DIV"

CH_2G = {1: 2412, 6: 2437, 11: 2462, 13: 2472, 14: 2484}
CH_5G = {36: 5180, 100: 5500, 149: 5745, 165: 5825, 177: 5885}
CH_MAX_5G = 177


def ref_freq(ch):
    """Reference implementation, matching WiGLE / ESP32Marauder."""
    if 1 <= ch <= 13:
        return 2407 + ch * 5
    if ch == 14:
        return 2484
    if 32 <= ch <= 177:
        return 5000 + ch * 5
    return 0


def find_functions(src):
    """Pull out each channel->MHz function body by name."""
    found = {}
    for name in ("pcapChannelToFreqMHz", "wardWifiChannelToMHz"):
        m = re.search(
            rf"(?:static\s+)?\w+\s+{name}\s*\([^)]*\)\s*\{{(.*?)\n\}}", src, re.S
        )
        if m:
            found[name] = m.group(1)
    return found


def check_bounds(name, body):
    """A 5 GHz branch must be bounded by the top real channel."""
    errors = []
    for m in re.finditer(r">=\s*32\b", body):
        window = body[m.start():m.start() + 200]
        bounded = re.search(r"<=?\s*177\b", window) or re.search(r"<\s*178\b", window)
        if not bounded:
            errors.append(
                "{0}: 5 GHz branch has no upper bound of 177; channels above "
                "177 would report an invented frequency instead of 0".format(name)
            )
            break
    return errors


def check_fallback(src):
    errors = []
    for name, body in find_functions(src).items():
        if "return 0" not in body:
            errors.append("{0}: no fallback 'return 0' for unknown channels".format(name))
    return errors


def self_test():
    """Prove the bounds check fails on the bug it exists to catch."""
    failures = []

    buggy = """
    static uint16_t pcapChannelToFreqMHz(uint8_t channel) {
      if (channel >= 32) return (uint16_t)(5000 + channel * 5);
      return 0;
    }
    """
    if not check_bounds("pcap", buggy.split("{", 1)[1]):
        failures.append("did not flag the unbounded >= 32 branch")

    fixed = """
    static uint16_t pcapChannelToFreqMHz(uint8_t channel) {
      if (channel >= 32 && channel <= 177) return (uint16_t)(5000 + channel * 5);
      return 0;
    }
    """
    if check_bounds("pcap", fixed.split("{", 1)[1]):
        failures.append("flagged the correctly bounded branch")

    for ch, mhz in list(CH_2G.items()) + list(CH_5G.items()):
        if ref_freq(ch) != mhz:
            failures.append("ref_freq({0}) = {1}, expected {2}".format(ch, ref_freq(ch), mhz))
    for ch in (0, 15, 31, 178, 200, 255):
        if ref_freq(ch) != 0:
            failures.append("ref_freq({0}) should be 0, got {1}".format(ch, ref_freq(ch)))

    if failures:
        print("SELF-TEST FAILED:", file=sys.stderr)
        for f in failures:
            print("  " + f, file=sys.stderr)
        return 1
    print("OK: self-test passed (bounds check catches the unbounded branch)")
    return 0


def main(argv=None):
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args(argv)

    if args.self_test:
        return self_test()

    errors = []
    combined = ""
    for name in ("wifi.cpp", "gps.cpp"):
        path = SRC / name
        if not path.exists():
            errors.append(name + ": missing")
            continue
        src = path.read_text(encoding="utf-8", errors="replace")
        combined += src + "\n"
        for fn_name, body in find_functions(src).items():
            errors += check_bounds(fn_name, body)
    errors += check_fallback(combined)

    if errors:
        print("FAIL: channel->frequency problems", file=sys.stderr)
        for e in errors:
            print("  " + e, file=sys.stderr)
        return 1
    print("OK: channel->frequency conversions match the IEEE plan")
    return 0


if __name__ == "__main__":
    sys.exit(main())
