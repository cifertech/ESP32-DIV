#!/usr/bin/env python3
"""Inspect Wi-Fi packet captures written by the SPECTRA firmware.

The device writes standard libpcap files with a 16-byte radiotap header
per frame (see buildRadiotapHeader() in ESP32-DIV/wifi.cpp). This tool
summarises management frames, deauthentication bursts, and probe requests
without needing Wireshark.

Usage:
    python3 tools/inspect_wifi_pcap.py capture.pcap
    python3 tools/inspect_wifi_pcap.py capture.pcap --deauths-only
    python3 tools/inspect_wifi_pcap.py --self-test

Exit codes: 0 = parsed, 1 = malformed/unsupported input, 2 = unreadable.
"""

from __future__ import annotations

import argparse
import collections
import struct
import sys
from dataclasses import dataclass, field

PCAP_MAGIC_LE = 0xA1B2C3D4
PCAP_MAGIC_BE = 0xD4C3B2A1
PCAP_MAGIC_NS_LE = 0xA1B23C4D  # nanosecond variant
PCAP_MAGIC_NS_BE = 0x4D3CB2A1

LINKTYPE_IEEE802_11 = 105
LINKTYPE_RADIOTAP = 127

# 802.11 management subtypes we care about.
SUBTYPE_ASSOC_REQ = 0
SUBTYPE_ASSOC_RESP = 1
SUBTYPE_PROBE_REQ = 4
SUBTYPE_PROBE_RESP = 5
SUBTYPE_BEACON = 8
SUBTYPE_DISASSOC = 10
SUBTYPE_AUTH = 11
SUBTYPE_DEAUTH = 12

SUBTYPE_NAMES = {
    SUBTYPE_ASSOC_REQ: "assoc-req",
    SUBTYPE_ASSOC_RESP: "assoc-resp",
    SUBTYPE_PROBE_REQ: "probe-req",
    SUBTYPE_PROBE_RESP: "probe-resp",
    SUBTYPE_BEACON: "beacon",
    SUBTYPE_DISASSOC: "disassoc",
    SUBTYPE_AUTH: "auth",
    SUBTYPE_DEAUTH: "deauth",
}


@dataclass
class ParseResult:
    linktype: int
    frames: int = 0
    truncated: int = 0
    subtypes: collections.Counter = field(default_factory=collections.Counter)
    deauth_senders: collections.Counter = field(default_factory=collections.Counter)
    probe_ssids: collections.Counter = field(default_factory=collections.Counter)
    parse_errors: int = 0


def _mac(raw: bytes) -> str:
    return ":".join(f"{b:02x}" for b in raw[:6])


def _strip_radiotap(frame: bytes, error_counter: list[int]) -> bytes | None:
    """Return the 802.11 frame after the radiotap header, or None."""
    if len(frame) < 4:
        error_counter[0] += 1
        return None
    version, _pad, it_len = struct.unpack_from("<BBH", frame, 0)
    if version != 0 or it_len < 8 or it_len > len(frame):
        error_counter[0] += 1
        return None
    return frame[it_len:]


def _parse_ssid_ies(frame: bytes) -> list[str]:
    """Extract SSIDs from tagged parameters (beacon/probe req/resp)."""
    # 24-byte management header, then fixed params, then IEs
    if len(frame) < 36:
        return []
    # Beacon/probe response have a 12-byte fixed body; probe request has none.
    subtype = (frame[0] >> 4) & 0x0F
    body_off = 24 + (12 if subtype in (SUBTYPE_BEACON, SUBTYPE_PROBE_RESP) else 0)
    if body_off >= len(frame):
        return []

    ssids: list[str] = []
    i = body_off
    while i + 2 <= len(frame):
        tag_id = frame[i]
        tag_len = frame[i + 1]
        i += 2
        if i + tag_len > len(frame):
            break
        if tag_id == 0:  # SSID
            raw = frame[i : i + tag_len]
            ssids.append(raw.decode("utf-8", errors="replace").replace("\x00", ""))
        i += tag_len
    return ssids


def parse_pcap(data: bytes) -> ParseResult:
    if len(data) < 24:
        raise ValueError("file shorter than a pcap global header")

    (magic,) = struct.unpack_from("<I", data, 0)
    if magic == PCAP_MAGIC_LE or magic == PCAP_MAGIC_NS_LE:
        endian = "<"
    elif magic == PCAP_MAGIC_BE or magic == PCAP_MAGIC_NS_BE:
        endian = ">"
    else:
        raise ValueError(f"not a pcap file (magic 0x{magic:08x})")

    linktype = struct.unpack_from(endian + "I", data, 20)[0]
    result = ParseResult(linktype=linktype)

    if linktype not in (LINKTYPE_RADIOTAP, LINKTYPE_IEEE802_11):
        raise ValueError(
            f"unsupported linktype {linktype}; expected radiotap (127) "
            "or IEEE 802.11 (105)"
        )

    offset = 24
    errors = [0]
    # Record header: ts_sec, ts_usec, incl_len, orig_len (16 bytes)
    while offset + 16 <= len(data):
        incl_len = struct.unpack_from(endian + "I", data, offset + 8)[0]
        offset += 16
        if incl_len == 0 or offset + incl_len > len(data):
            result.truncated += 1
            break
        frame = data[offset : offset + incl_len]
        offset += incl_len

        if linktype == LINKTYPE_RADIOTAP:
            stripped = _strip_radiotap(frame, errors)
            if stripped is None:
                continue
            frame = stripped

        if len(frame) < 2:
            result.parse_errors += 1
            continue

        ftype = (frame[0] >> 2) & 0x03
        subtype = (frame[0] >> 4) & 0x0F
        result.frames += 1

        if ftype != 0:  # management frames only
            result.subtypes[f"data/ctrl ({ftype}:{subtype})"] += 1
            continue

        name = SUBTYPE_NAMES.get(subtype, f"mgmt-{subtype}")
        result.subtypes[name] += 1

        if subtype == SUBTYPE_DEAUTH and len(frame) >= 16:
            result.deauth_senders[_mac(frame[10:16])] += 1
        elif subtype in (SUBTYPE_BEACON, SUBTYPE_PROBE_REQ, SUBTYPE_PROBE_RESP):
            for ssid in _parse_ssid_ies(frame):
                result.probe_ssids[ssid] += 1

    result.parse_errors += errors[0]
    return result


def print_report(result: ParseResult, deauths_only: bool) -> None:
    print(f"linktype: {result.linktype}")
    print(f"frames:   {result.frames}")
    if result.truncated:
        print(f"warning:  capture truncated ({result.truncated} bad record(s))")
    if result.parse_errors:
        print(f"warning:  {result.parse_errors} frame(s) could not be parsed")

    if not deauths_only:
        print("\nmanagement frames:")
        for name, count in result.subtypes.most_common():
            print(f"  {name:<20} {count}")

    deauth_total = sum(result.deauth_senders.values())
    print(f"\ndeauthentication frames: {deauth_total}")
    for mac, count in result.deauth_senders.most_common(10):
        print(f"  {mac}  {count}")

    if not deauths_only and result.probe_ssids:
        print("\nSSIDs seen in beacons/probes:")
        for ssid, count in result.probe_ssids.most_common(10):
            label = repr(ssid) if ssid else "<hidden>"
            print(f"  {label:<32} {count}")


def self_test() -> int:
    """Build a tiny synthetic capture and verify the parser."""
    import io

    def radiotap(chan: int = 1) -> bytes:
        # 8-byte radiotap: version 0, len 8, present 0
        return struct.pack("<BBHI", 0, 0, 8, 0)

    def mgmt(subtype: int, src: bytes, ssid: str | None = None) -> bytes:
        fc = bytes([subtype << 4, 0x00])
        hdr = fc + b"\x00\x00" + b"\xff" * 6 + src + b"\x00" * 6 + b"\x00\x00"
        if ssid is None:
            return hdr
        ie = bytes([0, len(ssid)]) + ssid.encode()
        return hdr + b"\x00" * 12 + ie

    frames = [
        mgmt(SUBTYPE_BEACON, bytes.fromhex("aabbccddeeff"), "TestNet"),
        mgmt(SUBTYPE_DEAUTH, bytes.fromhex("112233445566")),
        mgmt(SUBTYPE_DEAUTH, bytes.fromhex("112233445566")),
        mgmt(SUBTYPE_PROBE_REQ, bytes.fromhex("778899aabbcc"), "TestNet"),
    ]

    buf = io.BytesIO()
    buf.write(struct.pack("<IHHiIII", PCAP_MAGIC_LE, 2, 4, 0, 0, 65535, LINKTYPE_RADIOTAP))
    for i, frame in enumerate(frames):
        payload = radiotap() + frame
        buf.write(struct.pack("<IIII", i, 0, len(payload), len(payload)))
        buf.write(payload)

    try:
        result = parse_pcap(buf.getvalue())
    except ValueError as exc:
        print(f"self-test: FAIL: {exc}")
        return 1

    checks = [
        ("frame count", result.frames, 4),
        ("beacon count", result.subtypes["beacon"], 1),
        ("deauth count", result.subtypes["deauth"], 2),
        ("deauth sender", result.deauth_senders["11:22:33:44:55:66"], 2),
        ("ssid", result.probe_ssids["TestNet"], 2),
    ]
    failures = 0
    for name, got, want in checks:
        ok = got == want
        print(f"self-test: {name}: {'ok' if ok else f'FAIL (got {got}, want {want})'}")
        failures += 0 if ok else 1

    # A non-pcap file must be rejected, not crash.
    try:
        parse_pcap(b"definitely not a pcap file")
    except ValueError:
        print("self-test: rejects garbage: ok")
    else:
        print("self-test: rejects garbage: FAIL")
        failures += 1

    total = len(checks) + 1
    print(f"self-test: {total - failures}/{total} passed")
    return 0 if failures == 0 else 1


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Summarise a SPECTRA Wi-Fi packet capture."
    )
    parser.add_argument("pcap", nargs="?", help="path to a .pcap/.cap file")
    parser.add_argument(
        "--deauths-only", action="store_true", help="only report deauth frames"
    )
    parser.add_argument("--self-test", action="store_true", help="run built-in checks")
    args = parser.parse_args(argv)

    if args.self_test:
        return self_test()
    if not args.pcap:
        parser.error("provide a capture file or --self-test")

    try:
        with open(args.pcap, "rb") as fh:
            data = fh.read()
    except OSError as exc:
        print(f"error: cannot read {args.pcap}: {exc}", file=sys.stderr)
        return 2

    try:
        result = parse_pcap(data)
    except ValueError as exc:
        print(f"error: {exc}", file=sys.stderr)
        return 1

    print_report(result, args.deauths_only)
    return 0


if __name__ == "__main__":
    sys.exit(main())
