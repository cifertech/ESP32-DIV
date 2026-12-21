#!/usr/bin/env python3
"""Keep checked-in ESP Web Tools manifests aligned with published assets."""
import json
from pathlib import Path

root = Path(__file__).resolve().parents[1]
tag = "v1.7.2-build.973f20e"
expected = {
    "docs/manifest.json": ("ESP32-S3", f"ESP32-DIV-v2-v1.7.2.bin"),
    "docs/manifest-v1.json": ("ESP32", f"ESP32-DIV-v1-v1.7.2.bin"),
    "docs/manifest-cyd.json": ("ESP32", f"ESP32-DIV-cyd-v1.7.2.bin"),
}
base = f"https://github.com/deoviron3d/ESP32-DIV/releases/download/{tag}/"
for rel, (chip, asset) in expected.items():
    data = json.loads((root / rel).read_text())
    build = data["builds"][0]
    part = build["parts"][0]
    assert build["chipFamily"] == chip, f"{rel}: wrong chip family"
    assert part["offset"] == 0, f"{rel}: merged image must start at offset zero"
    assert part["path"] == base + asset, f"{rel}: stale or mismatched release asset path"
print("ESP Web Tools manifests point at the published V2, V1 and CYD release assets")
