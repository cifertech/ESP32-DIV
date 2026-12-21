#!/usr/bin/env python3
"""Regression tests for merged-image layout checks used before publishing."""
import tempfile
import unittest
from pathlib import Path

from tools.verify_merged_firmware import APP_OFFSET, PARTITION_TABLE_OFFSET, verify


class MergedFirmwareVerificationTests(unittest.TestCase):
    def setUp(self):
        self.tmp = tempfile.TemporaryDirectory()
        self.image = Path(self.tmp.name) / "merged.bin"
        payload = bytearray(500_000)
        payload[0] = 0xE9  # V2 bootloader offset
        payload[0x1000] = 0xE9  # V1/CYD bootloader offset
        payload[PARTITION_TABLE_OFFSET:PARTITION_TABLE_OFFSET + 2] = b"\xaa\x50"
        payload[APP_OFFSET] = 0xE9
        self.image.write_bytes(payload)

    def tearDown(self):
        self.tmp.cleanup()

    def test_accepts_each_board_layout(self):
        for profile in ("v2", "v1", "cyd"):
            with self.subTest(profile=profile):
                self.assertEqual(verify(self.image, profile), [])

    def test_rejects_bad_v2_bootloader_offset(self):
        payload = bytearray(self.image.read_bytes())
        payload[0] = 0
        self.image.write_bytes(payload)
        self.assertTrue(any("bootloader" in e for e in verify(self.image, "v2")))

    def test_rejects_missing_partition_table(self):
        payload = bytearray(self.image.read_bytes())
        payload[PARTITION_TABLE_OFFSET:PARTITION_TABLE_OFFSET + 2] = b"\x00\x00"
        self.image.write_bytes(payload)
        self.assertTrue(any("partition-table" in e for e in verify(self.image, "v2")))

    def test_rejects_missing_application(self):
        payload = bytearray(self.image.read_bytes())
        payload[APP_OFFSET] = 0
        self.image.write_bytes(payload)
        self.assertTrue(any("application" in e for e in verify(self.image, "v2")))

    def test_rejects_truncated_image_and_unknown_profile(self):
        self.image.write_bytes(b"\x00" * 32)
        self.assertTrue(verify(self.image, "v2"))
        self.assertTrue(verify(self.image, "bad-profile"))


if __name__ == "__main__":
    unittest.main()
