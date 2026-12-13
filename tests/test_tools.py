#!/usr/bin/env python3
"""Host tests for tools/check_touch_settings.py and tools/inspect_wifi_pcap.py.

Run: python3 -m unittest tests.test_tools -v   (from the repo root)
     or: python3 tests/test_tools.py
"""

from __future__ import annotations

import io
import json
import struct
import sys
import tempfile
import unittest
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(REPO / "tools"))

import check_touch_settings as settings_tool  # noqa: E402
import inspect_wifi_pcap as pcap_tool  # noqa: E402


class TouchSettingsTests(unittest.TestCase):
    def test_valid_v2_profile(self):
        errors, _ = settings_tool.validate(
            {
                "board": "esp32-div-v2",
                "touch": {"xMin": 250, "xMax": 3850, "yMin": 3850, "yMax": 250},
            }
        )
        self.assertEqual(errors, [])

    def test_out_of_range(self):
        errors, _ = settings_tool.validate(
            {
                "board": "cyd",
                "touch": {"xMin": -20, "xMax": 4100, "yMin": 0, "yMax": 4000},
            }
        )
        self.assertTrue(any("ADC range" in e for e in errors))

    def test_degenerate_span(self):
        errors, _ = settings_tool.validate(
            {"touch": {"xMin": 500, "xMax": 500, "yMin": 0, "yMax": 4000}}
        )
        self.assertTrue(any("degenerate" in e for e in errors))

    def test_small_span_warns_as_error(self):
        errors, _ = settings_tool.validate(
            {"touch": {"xMin": 1000, "xMax": 1050, "yMin": 0, "yMax": 4000}}
        )
        self.assertTrue(any("suspiciously small" in e for e in errors))

    def test_missing_touch_block(self):
        errors, _ = settings_tool.validate({"board": "cyd"})
        self.assertTrue(any("touch" in e for e in errors))

    def test_missing_board_is_a_warning_not_an_error(self):
        errors, warnings = settings_tool.validate(
            {"touch": {"xMin": 250, "xMax": 3850, "yMin": 250, "yMax": 3850}}
        )
        self.assertEqual(errors, [])
        self.assertTrue(any("board" in w for w in warnings))

    def test_unknown_board_warns(self):
        _, warnings = settings_tool.validate(
            {
                "board": "some-future-board",
                "touch": {"xMin": 250, "xMax": 3850, "yMin": 250, "yMax": 3850},
            }
        )
        self.assertTrue(any("unknown board" in w for w in warnings))

    def test_brightness_range(self):
        errors, _ = settings_tool.validate(
            {
                "brightness": 300,
                "touch": {"xMin": 250, "xMax": 3850, "yMin": 250, "yMax": 3850},
            }
        )
        self.assertTrue(any("brightness" in e for e in errors))

    def test_boolean_is_not_an_int(self):
        errors, _ = settings_tool.validate(
            {"touch": {"xMin": True, "xMax": 3850, "yMin": 250, "yMax": 3850}}
        )
        self.assertTrue(errors)

    def test_cli_rejects_empty_file(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "settings.json"
            path.write_text("")
            self.assertEqual(settings_tool.check_file(str(path)), 1)

    def test_cli_accepts_valid_file(self):
        with tempfile.TemporaryDirectory() as tmp:
            path = Path(tmp) / "settings.json"
            path.write_text(
                json.dumps(
                    {
                        "board": "esp32-div-v2",
                        "touch": {"xMin": 250, "xMax": 3850, "yMin": 3850, "yMax": 250},
                    }
                )
            )
            self.assertEqual(settings_tool.check_file(str(path)), 0)

    def test_cli_missing_file(self):
        self.assertEqual(settings_tool.check_file("/nonexistent/settings.json"), 2)

    def test_self_test_passes(self):
        self.assertEqual(settings_tool.self_test(), 0)


def _radiotap() -> bytes:
    return struct.pack("<BBHI", 0, 0, 8, 0)


def _mgmt(subtype: int, src: bytes, ssid: str | None = None) -> bytes:
    fc = bytes([subtype << 4, 0x00])
    header = fc + b"\x00\x00" + b"\xff" * 6 + src + b"\x00" * 6 + b"\x00\x00"
    if ssid is None:
        return header
    return header + b"\x00" * 12 + bytes([0, len(ssid)]) + ssid.encode()


def build_pcap(frames: list[bytes], linktype: int = 127) -> bytes:
    buf = io.BytesIO()
    buf.write(
        struct.pack("<IHHiIII", pcap_tool.PCAP_MAGIC_LE, 2, 4, 0, 0, 65535, linktype)
    )
    for i, frame in enumerate(frames):
        payload = (_radiotap() if linktype == 127 else b"") + frame
        buf.write(struct.pack("<IIII", i, 0, len(payload), len(payload)))
        buf.write(payload)
    return buf.getvalue()


class PcapTests(unittest.TestCase):
    def test_beacon_and_deauth(self):
        data = build_pcap(
            [
                _mgmt(8, bytes.fromhex("aabbccddeeff"), "Net"),
                _mgmt(12, bytes.fromhex("112233445566")),
                _mgmt(12, bytes.fromhex("112233445566")),
            ]
        )
        result = pcap_tool.parse_pcap(data)
        self.assertEqual(result.frames, 3)
        self.assertEqual(result.subtypes["beacon"], 1)
        self.assertEqual(result.subtypes["deauth"], 2)
        self.assertEqual(result.deauth_senders["11:22:33:44:55:66"], 2)

    def test_truncated_record_is_reported(self):
        data = build_pcap([_mgmt(12, b"\x00" * 6)])
        truncated = data[:-3]
        result = pcap_tool.parse_pcap(truncated)
        self.assertEqual(result.truncated, 1)

    def test_raw_80211_linktype(self):
        data = build_pcap([_mgmt(4, b"\x00" * 6, "ProbeNet")], linktype=105)
        result = pcap_tool.parse_pcap(data)
        self.assertEqual(result.linktype, 105)
        self.assertEqual(result.probe_ssids["ProbeNet"], 1)

    def test_garbage_is_rejected(self):
        with self.assertRaises(ValueError):
            pcap_tool.parse_pcap(b"not a pcap at all, definitely not")

    def test_unsupported_linktype_is_rejected(self):
        buf = io.BytesIO()
        buf.write(struct.pack("<IHHiIII", pcap_tool.PCAP_MAGIC_LE, 2, 4, 0, 0, 65535, 1))
        with self.assertRaises(ValueError):
            pcap_tool.parse_pcap(buf.getvalue())

    def test_bad_radiotap_does_not_crash(self):
        buf = io.BytesIO()
        buf.write(
            struct.pack("<IHHiIII", pcap_tool.PCAP_MAGIC_LE, 2, 4, 0, 0, 65535, 127)
        )
        payload = b"\x00\x00\xff\xff"  # claims an impossible radiotap length
        buf.write(struct.pack("<IIII", 0, 0, len(payload), len(payload)))
        buf.write(payload)
        result = pcap_tool.parse_pcap(buf.getvalue())
        self.assertEqual(result.parse_errors, 1)

    def test_self_test_passes(self):
        self.assertEqual(pcap_tool.self_test(), 0)


if __name__ == "__main__":
    unittest.main(verbosity=2)
