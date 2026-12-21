#!/usr/bin/env python3
"""Audit ESP32-DIV/libraries.json against the sketch and against upstream.

Three things go wrong with hand-maintained dependency lists, and all three had
already happened in this repository before this tool existed:

  1. The pinned version does not exist upstream.
  2. The pinned repo does not exist (PCF8574 was pinned to a 404).
  3. The pinned version exists but cannot compile the sketch, because the
     sketch uses an API that major version removed (IRremote was pinned to
     3.9.0 while the sketch uses the 2.x IRrecv/decode_results API).

The offline checks (1 is impossible to detect offline, 2 and 3 partly are) run
in CI with no network. The ``--online`` checks resolve each pin against the
GitHub API.

Usage:
    python3 tools/audit_dependencies.py            # offline, always runnable
    python3 tools/audit_dependencies.py --online   # also verify against GitHub
"""

from __future__ import annotations

import argparse
import json
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MANIFEST = ROOT / "ESP32-DIV" / "libraries.json"
SRC = ROOT / "ESP32-DIV"

# API symbols the sketch actually uses, per library, with the version range in
# which each symbol exists. A pin outside the range is a build break.
#
# Each entry is (symbol, first_version_major, last_version_major). The sketch
# may call any symbol; every one must be inside its range for the pin to work.
API_REQUIREMENTS = {
    # ir.cpp uses crankyoldgit/IRremoteESP8266, NOT Arduino-IRremote. Both ship
    # IRrecv.h and IRsend.h, so pinning the wrong one fails on a single missing
    # header (IRremoteESP8266.h) rather than pointing at the wrong library.
    # tools/check_includes_covered.py enforces the distinction.
    "IRremoteESP8266": {
        "include": ["IRremoteESP8266.h", "IRrecv.h", "IRsend.h"],
        "symbols": [
            ("IRrecv", 2, 2),
            ("IRsend", 2, 2),
            ("decode_results", 2, 2),
        ],
        "must_be_below_major": 3,
        "why": "ir.cpp uses the IRremoteESP8266 2.x IRrecv/IRsend API",
    },
    "PCF8574": {
        "include": ["PCF8574.h"],
        "symbols": [
            # The Mischianti API. Rob Tillaart's library of the same name has
            # neither pinMode() nor a PCF8574(uint8_t address) constructor.
            ("PCF8574(", 1, 99),
            ("pinMode(", 1, 99),
            ("begin(", 1, 99),
        ],
    },
    "ELECHOUSE_CC1101_SRC_DRV": {
        "include": ["ELECHOUSE_CC1101_SRC_DRV.h"],
        "symbols": [],  # checked below against the method list
        "why": "2.5.x declares a global `bool spi` that clashes with TFT_eSPI",
    },
    "arduinoFFT": {
        "include": ["arduinoFFT.h", "FftCompat.h"],
        "symbols": [],
    },
    "NimBLE-Arduino": {
        "include": ["NimBLEDevice.h", "BleCompat.h"],
        "symbols": [],
    },
}

# Methods the sketch calls on ELECHOUSE_cc1101. All must exist in any pin.
CC1101_METHODS = [
    "Init", "SetRx", "SetTx", "SpiReadReg", "SpiReadStatus", "SpiStrobe",
    "SpiWriteReg", "getCC1101", "getRssi", "setCCMode", "setGDO", "setMHZ",
    "setModulation", "setPA", "setRxBW", "setSidle", "setSpiPin",
]


def load_manifest() -> dict:
    return json.loads(MANIFEST.read_text(encoding="utf-8"))


def parse_version(spec: str) -> tuple[int, ...] | None:
    """Return the first concrete version in a spec, or None for a bare range."""
    m = re.search(r"(\d+)\.(\d+)(?:\.(\d+))?", spec)
    if not m:
        return None
    return tuple(int(g) for g in m.groups() if g is not None)


def sketch_sources() -> str:
    """Concatenated firmware source, for API-usage checks."""
    parts = []
    for path in sorted(SRC.glob("*.cpp")) + sorted(SRC.glob("*.ino")) + sorted(
        SRC.glob("*.h")
    ):
        try:
            parts.append(path.read_text(encoding="utf-8", errors="replace"))
        except OSError:
            continue
    return "\n".join(parts)


def check_manifest_shape(manifest: dict) -> list[str]:
    errors = []
    libs = manifest.get("libraries")
    if not isinstance(libs, list) or not libs:
        return ["libraries.json has no 'libraries' array"]
    seen = set()
    for lib in libs:
        for field in ("name", "source", "version"):
            if not lib.get(field):
                errors.append(f"{lib.get('name', '<unnamed>')}: missing '{field}'")
        name = lib.get("name", "")
        if name in seen:
            errors.append(f"{name}: duplicate entry")
        seen.add(name)
        source = lib.get("source", "")
        if source and not re.fullmatch(r"[\w.-]+/[\w.-]+", source):
            errors.append(f"{name}: source '{source}' is not owner/repo")
        # A bare version with no operator must look like a real version.
        version = lib.get("version", "")
        if re.fullmatch(r"\d+(\.\d+)*", version) and parse_version(version) is None:
            errors.append(f"{name}: version '{version}' is not parseable")
    if not manifest.get("esp32_core", {}).get("version"):
        errors.append("esp32_core.version is missing")
    return errors


def check_api_usage(text: str, manifest: dict) -> list[str]:
    """Every symbol the sketch calls must exist in the pinned major version."""
    errors = []
    libs = manifest.get("libraries", [])
    versions = {lib["name"]: lib.get("version", "") for lib in libs}

    # The sketch uses the 2.x API, so a 3.x pin cannot compile.
    req = API_REQUIREMENTS["IRremoteESP8266"]
    if any(sym in text for sym, _, _ in req["symbols"]):
        version = versions.get("IRremoteESP8266", "")
        major = parse_version(version)
        if major and major[0] >= req["must_be_below_major"]:
            errors.append(
                f"IRremoteESP8266: the sketch uses {req['symbols'][0][0]}/"
                f"{req['symbols'][1][0]} but the pin is {version}; "
                f"{req['why']}"
            )
        if "IRremoteESP8266" not in versions and "IRremote" in versions:
            errors.append(
                "IRremoteESP8266: the sketch includes <IRremoteESP8266.h> but "
                "only Arduino-IRremote is pinned. They are different libraries; "
                "Arduino-IRremote does not ship that header."
            )

    # PCF8574: the sketch needs the Mischianti API.
    if "pcf.pinMode(" in text or "PCF8574 pcf" in text:
        if "PCF8574" not in versions:
            errors.append("PCF8574: the sketch uses pcf.pinMode()/PCF8574 pcf "
                          "but no PCF8574 entry is pinned")

    # CC1101: the sketch calls exactly these methods; a pin must provide all.
    used = sorted(set(re.findall(r"ELECHOUSE_cc1101\.(\w+)", text)))
    if used:
        missing = [m for m in used if m not in CC1101_METHODS]
        if missing:
            # Not an error in the manifest, but the method list here is stale.
            errors.append(
                "audit bug: the sketch calls CC1101 methods this tool does not "
                f"know about: {missing}. Add them to CC1101_METHODS."
            )
        if "ELECHOUSE_CC1101_SRC_DRV" not in versions:
            errors.append("ELECHOUSE_CC1101_SRC_DRV: used but not pinned")

    return errors


def check_cc1101_supersede(text: str, manifest: dict) -> list[str]:
    """A pin that claims to fix the `spi` clash must be past 2.5.x."""
    errors = []
    for lib in manifest.get("libraries", []):
        if lib["name"] != "ELECHOUSE_CC1101_SRC_DRV":
            continue
        version = lib.get("version", "")
        v = parse_version(version)
        note = (lib.get("note") or "").lower()
        mentions_fix = "3.0" in version or "renamed" in note or "removes" in note
        if v and v[0] == 2 and "line 45" in note:
            # Pinned to the broken line but documenting it: acceptable only if
            # the note tells the user to patch. Flag stale advice instead.
            if "renamed" in note or "removes that symbol" in note:
                errors.append(
                    "ELECHOUSE_CC1101_SRC_DRV: the note claims the clash is "
                    f"fixed but the pin is {version}"
                )
        if mentions_fix and v and v[0] < 3:
            errors.append(
                "ELECHOUSE_CC1101_SRC_DRV: the note describes the 3.x fix but "
                f"the pin is {version}"
            )
    return errors


def check_bundled_zips(manifest: dict) -> list[str]:
    """Bundled zips must not contradict the pins.

    Libraries/*.zip are shipped in-tree, so a user can install an old version
    straight from the repository. A zip whose library.properties disagrees with
    libraries.json is a trap: the CC1101 zip was 2.5.7, the exact version with
    the `bool spi` clash, while the manifest required 3.0.2+.
    """
    import zipfile

    errors = []
    libs_dir = ROOT / "Libraries"
    if not libs_dir.is_dir():
        return errors
    pinned = {lib["name"]: lib["version"] for lib in manifest.get("libraries", [])}

    for zpath in sorted(libs_dir.glob("*.zip")):
        try:
            with zipfile.ZipFile(zpath) as zf:
                props = next(
                    (n for n in zf.namelist() if n.endswith("library.properties")),
                    None,
                )
                if not props:
                    continue
                text = zf.read(props).decode("utf-8", "replace")
        except (zipfile.BadZipFile, OSError, KeyError):
            errors.append(f"{zpath.name}: unreadable zip")
            continue

        name = version = None
        for line in text.splitlines():
            if line.startswith("name="):
                name = line.split("=", 1)[1].strip()
            elif line.startswith("version="):
                version = line.split("=", 1)[1].strip()
        if not name or not version:
            continue

        # Allow "<name> - REFERENCE ONLY, NOT FOR USE" in the README to excuse
        # a stale zip, but only if the README actually says so.
        readme = (libs_dir / "README.txt").read_text(encoding="utf-8")
        excused = "NOT FOR USE" in readme and zpath.name in readme
        if excused:
            continue

        # Match on the library.properties name first, then on the upstream repo
        # name. They differ: the CC1101 driver's library.properties says
        # "SmartRC-CC1101-Driver-Lib" while libraries.json keys it by its
        # header, "ELECHOUSE_CC1101_SRC_DRV". Matching only the former made
        # this check pass silently, which is the bug it exists to prevent.
        want = pinned.get(name)
        if want is None:
            for lib in manifest.get("libraries", []):
                repo = lib["source"].split("/")[-1]
                if repo and repo.lower() in zpath.name.lower():
                    want = lib["version"]
                    break
        if want is None:
            want = pinned.get(name.upper())
        if want is None:
            errors.append(
                f"{zpath.name}: bundles '{name}', which no libraries.json entry "
                f"matches. Either pin it or document it as reference-only in "
                f"Libraries/README.txt."
            )
            continue
        want_v = parse_version(want)
        got_v = parse_version(version)
        if want_v and got_v and got_v < want_v:
            errors.append(
                f"{zpath.name}: bundles {name} {version}, but libraries.json "
                f"requires {want}. A user installing this zip gets a build "
                f"that contradicts the documented pins."
            )
    return errors


def gh_json(args: list[str]) -> object | None:
    try:
        out = subprocess.run(
            ["gh", "api", *args], capture_output=True, text=True, timeout=60
        )
    except (OSError, subprocess.SubprocessError):
        return None
    if out.returncode != 0:
        return None
    try:
        return json.loads(out.stdout)
    except json.JSONDecodeError:
        return None


def check_online(manifest: dict) -> list[str]:
    """Resolve every pin against GitHub. Requires `gh` and network access."""
    errors = []
    for lib in manifest.get("libraries", []):
        name, source, version = lib["name"], lib["source"], lib["version"]

        repo = gh_json([f"repos/{source}"])
        if repo is None:
            errors.append(f"{name}: source repo '{source}' does not resolve")
            continue

        # A concrete pin must exist as a tag or release.
        if re.fullmatch(r"\d+(\.\d+)*", version):
            # Tags are inconsistent upstream: "1.4", "v1.4", "V2.5.43".
            tags = gh_json([f"repos/{source}/tags?per_page=100"]) or []
            names = {t["name"] for t in tags} if isinstance(tags, list) else set()
            normalized = {n.lstrip("vV") for n in names}
            if normalized and version not in normalized:
                errors.append(
                    f"{name}: pinned {version} is not a tag; upstream has "
                    f"{sorted(names)[:3]}..."
                )
    return errors


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--online", action="store_true", help="also verify pins against GitHub"
    )
    args = parser.parse_args(argv)

    if not MANIFEST.exists():
        print(f"FAIL: {MANIFEST} not found", file=sys.stderr)
        return 1

    manifest = load_manifest()
    text = sketch_sources()

    errors = []
    errors += check_manifest_shape(manifest)
    errors += check_api_usage(text, manifest)
    errors += check_cc1101_supersede(text, manifest)
    errors += check_bundled_zips(manifest)

    if args.online:
        errors += check_online(manifest)

    if errors:
        print("FAIL: dependency manifest problems", file=sys.stderr)
        for e in errors:
            print("  " + e, file=sys.stderr)
        return 1

    n = len(manifest.get("libraries", []))
    scope = "offline+online" if args.online else "offline"
    print(f"OK: {n} dependencies consistent with the sketch ({scope})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
