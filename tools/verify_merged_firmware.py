#!/usr/bin/env python3
"""Fail closed if a merged ESP32-DIV image is incomplete or misaligned.

Merged images are flashed at offset zero and must contain a bootloader,
partition table, and app at the fixed offsets emitted by the build workflow.
"""
from __future__ import annotations

import argparse
from pathlib import Path
import sys

PROFILES = {
    "v2": {"boot": 0x0000, "chip": "ESP32-S3"},
    "v1": {"boot": 0x1000, "chip": "ESP32"},
    "cyd": {"boot": 0x1000, "chip": "ESP32"},
}
PARTITION_TABLE_OFFSET = 0x8000
APP_OFFSET = 0x10000
MIN_IMAGE_SIZE = 400_000
MAX_IMAGE_SIZE = 16 * 1024 * 1024


def verify(path: Path, profile: str) -> list[str]:
    if profile not in PROFILES:
        return [f"unknown profile {profile!r}; expected one of {', '.join(PROFILES)}"]
    if not path.is_file():
        return [f"{path}: file does not exist"]
    size = path.stat().st_size
    errors = []
    if not MIN_IMAGE_SIZE <= size <= MAX_IMAGE_SIZE:
        errors.append(f"{path}: implausible size {size} bytes")
    with path.open("rb") as image:
        def at(offset: int, length: int) -> bytes:
            image.seek(offset)
            return image.read(length)

        boot_offset = PROFILES[profile]["boot"]
        if at(boot_offset, 1) != b"\xe9":
            errors.append(f"{path}: missing bootloader image magic at 0x{boot_offset:x}")
        if at(PARTITION_TABLE_OFFSET, 2) != b"\xaa\x50":
            errors.append(f"{path}: missing partition-table magic at 0x{PARTITION_TABLE_OFFSET:x}")
        if at(APP_OFFSET, 1) != b"\xe9":
            errors.append(f"{path}: missing application image magic at 0x{APP_OFFSET:x}")
    return errors


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("profile", choices=PROFILES)
    parser.add_argument("image", type=Path)
    args = parser.parse_args()
    errors = verify(args.image, args.profile)
    if errors:
        for error in errors:
            print(f"::error::{error}", file=sys.stderr)
        return 1
    print(f"verified {args.profile} merged image: {args.image} ({args.image.stat().st_size // 1024} KiB)")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
