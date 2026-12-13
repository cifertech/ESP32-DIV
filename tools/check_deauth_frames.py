#!/usr/bin/env python3
"""Check that the fix for upstream issue #253 is still in place.

Issue #253: three deauth senders wrote `frame[26] = 7` on a 26-byte array. The
802.11 reason code lives at bytes 24-25, so the old code wrote one byte past the
end of the frame (undefined behaviour, silently corrupting the adjacent static)
and never actually set the reason code.

This script locates every deauth frame write in ESP32-DIV/wifi.cpp and asserts:
  * no subscript exceeds the declared frame length
  * the reason code is written at offset 24, not 26
  * the sent length matches the declared array size
"""

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "ESP32-DIV" / "wifi.cpp"

EXPECTED_REASON_OFFSET = 24
EXPECTED_FRAME_LEN = 26


def main():
    if not SRC.exists():
        print(f"FAIL: {SRC} not found", file=sys.stderr)
        return 1
    text = SRC.read_text(encoding="utf-8")
    failures = []

    # 1. The frame templates must be 26 bytes: 24 header bytes + 2 reason bytes.
    for m in re.finditer(
        r"(?:static\s+)?(?:const\s+)?uint8_t\s+(\w*deauth_frame_default)\s*\[\s*(\d+)\s*\]",
        text,
    ):
        name, size = m.group(1), int(m.group(2))
        if size != EXPECTED_FRAME_LEN:
            failures.append(
                f"{name} is {size} bytes, expected {EXPECTED_FRAME_LEN}"
            )

    # 2. No literal subscript may reach past the end of a 26-byte frame.
    for m in re.finditer(r"(\w*deauth_frame)\s*\[\s*(\d+)\s*\]", text):
        name, idx = m.group(1), int(m.group(2))
        if idx >= EXPECTED_FRAME_LEN:
            failures.append(
                f"{name}[{idx}] writes past the {EXPECTED_FRAME_LEN}-byte frame "
                f"(reason code belongs at {EXPECTED_REASON_OFFSET})"
            )

    # 3. The symbolic offsets must be the documented values.
    m = re.search(r"DEAUTH_REASON_OFFSET\s*=\s*(\d+)", text)
    if not m:
        failures.append("DEAUTH_REASON_OFFSET is not defined in wifi.cpp")
    elif int(m.group(1)) != EXPECTED_REASON_OFFSET:
        failures.append(
            f"DEAUTH_REASON_OFFSET is {m.group(1)}, expected {EXPECTED_REASON_OFFSET}"
        )

    m = re.search(r"DEAUTH_FRAME_LEN\s*=\s*(\d+)", text)
    if not m:
        failures.append("DEAUTH_FRAME_LEN is not defined in wifi.cpp")
    elif int(m.group(1)) != EXPECTED_FRAME_LEN:
        failures.append(
            f"DEAUTH_FRAME_LEN is {m.group(1)}, expected {EXPECTED_FRAME_LEN}"
        )

    # 4. Every deauth send must transmit a full frame.
    for m in re.finditer(r"send_raw_frame\(\s*(\w+)\s*,\s*(\d+)\s*\)", text):
        name, size = m.group(1), int(m.group(2))
        if "deauth" in name and size != EXPECTED_FRAME_LEN:
            failures.append(
                f"send_raw_frame({name}, {size}) truncates the frame; "
                f"expected {EXPECTED_FRAME_LEN}"
            )

    # 5. The sanity-check stub must be guarded on core version (#253 linker fix).
    if "ieee80211_raw_frame_sanity_check" in text:
        if "ESP32DIV_NO_SANITY_STUB" not in text:
            failures.append(
                "ieee80211_raw_frame_sanity_check stub is not guarded; it "
                "collides with libnet80211.a on ESP32 core 2.0.17+"
            )

    if failures:
        print("FAIL: deauth frame geometry regressed", file=sys.stderr)
        for f in failures:
            print("  " + f, file=sys.stderr)
        return 1

    print("OK: deauth frames are 26 bytes with the reason code at offset 24")
    return 0


if __name__ == "__main__":
    sys.exit(main())
