#!/usr/bin/env python3
"""Check a SPECTRA touch-calibration settings file before flashing it.

The firmware validates touch ranges itself, but a bad file usually means
the user calibrated the wrong board profile or edited JSON by hand. This
tool catches those mistakes on the host, where the error message can be
specific.

Usage:
    python3 tools/check_touch_settings.py path/to/settings.json
    python3 tools/check_touch_settings.py --self-test

Exit codes: 0 = valid, 1 = invalid, 2 = unreadable input.
"""

from __future__ import annotations

import argparse
import json
import sys
from dataclasses import dataclass

RAW_MIN = 0
RAW_MAX = 4095  # XPT2046 is a 12-bit ADC

# Board profiles defined in ESP32-DIV/shared.h. Y is stored reversed on
# the non-CYD boards; both orders are accepted here because the firmware's
# calibration routine writes whichever the board needs.
KNOWN_BOARDS = {
    "esp32-div-v1",
    "esp32-div-v2",
    "cyd",
}


@dataclass
class TouchRange:
    x_min: int
    x_max: int
    y_min: int
    y_max: int


def _as_int(value: object, field: str, errors: list[str]) -> int | None:
    if isinstance(value, bool) or not isinstance(value, int):
        errors.append(f"{field}: expected an integer, got {type(value).__name__}")
        return None
    return value


def parse_touch_block(doc: dict, errors: list[str]) -> TouchRange | None:
    """Extract and validate the four calibration values."""
    touch = doc.get("touch")
    if not isinstance(touch, dict):
        errors.append("missing or invalid 'touch' object")
        return None

    values: dict[str, int] = {}
    for key, label in (
        ("xMin", "touch.xMin"),
        ("xMax", "touch.xMax"),
        ("yMin", "touch.yMin"),
        ("yMax", "touch.yMax"),
    ):
        if key not in touch:
            errors.append(f"missing {label}")
            continue
        parsed = _as_int(touch[key], label, errors)
        if parsed is not None:
            values[key] = parsed

    if len(values) != 4:
        return None

    for key, value in values.items():
        if not RAW_MIN <= value <= RAW_MAX:
            errors.append(
                f"touch.{key}: {value} outside 12-bit ADC range "
                f"[{RAW_MIN}, {RAW_MAX}]"
            )

    # A degenerate span (min == max) would divide by zero in an unguarded
    # mapper. The firmware guards it, but the file is still wrong.
    if values["xMin"] == values["xMax"]:
        errors.append("touch.xMin == touch.xMax (degenerate X span)")
    if values["yMin"] == values["yMax"]:
        errors.append("touch.yMin == touch.yMax (degenerate Y span)")

    # Very small spans mean one target was registered twice; calibration
    # will feel uncontrollable even though it passes the range checks.
    min_span = 200
    if abs(values["xMax"] - values["xMin"]) < min_span:
        errors.append(
            f"X span {abs(values['xMax'] - values['xMin'])} raw counts is "
            f"suspiciously small (< {min_span}); recalibrate"
        )
    if abs(values["yMax"] - values["yMin"]) < min_span:
        errors.append(
            f"Y span {abs(values['yMax'] - values['yMin'])} raw counts is "
            f"suspiciously small (< {min_span}); recalibrate"
        )

    if errors:
        return None

    return TouchRange(
        x_min=values["xMin"],
        x_max=values["xMax"],
        y_min=values["yMin"],
        y_max=values["yMax"],
    )


def validate(doc: object) -> tuple[list[str], list[str]]:
    """Return (errors, warnings) for a decoded settings document."""
    errors: list[str] = []
    warnings: list[str] = []

    if not isinstance(doc, dict):
        return ["top-level JSON value must be an object"], warnings

    board = doc.get("board")
    if board is None:
        warnings.append(
            "no 'board' field: saved calibration will be reused on any "
            "board profile (firmware treats a missing board as a match)"
        )
    elif not isinstance(board, str):
        errors.append("'board' must be a string")
    elif board not in KNOWN_BOARDS:
        warnings.append(
            f"unknown board profile '{board}' (known: {', '.join(sorted(KNOWN_BOARDS))})"
        )

    parse_touch_block(doc, errors)

    brightness = doc.get("brightness")
    if brightness is not None:
        if isinstance(brightness, bool) or not isinstance(brightness, int):
            errors.append("'brightness' must be an integer")
        elif not 0 <= brightness <= 255:
            errors.append(f"'brightness' {brightness} outside [0, 255]")

    return errors, warnings


def check_file(path: str) -> int:
    try:
        with open(path, "r", encoding="utf-8") as fh:
            raw = fh.read()
    except OSError as exc:
        print(f"error: cannot read {path}: {exc}", file=sys.stderr)
        return 2

    if not raw.strip():
        print(f"error: {path} is empty (partial write?)", file=sys.stderr)
        return 1

    try:
        doc = json.loads(raw)
    except json.JSONDecodeError as exc:
        print(f"error: {path} is not valid JSON: {exc}", file=sys.stderr)
        return 1

    errors, warnings = validate(doc)
    for warning in warnings:
        print(f"warning: {warning}")
    for error in errors:
        print(f"error: {error}")

    if errors:
        print(f"\n{path}: INVALID ({len(errors)} error(s))")
        return 1

    print(f"{path}: OK")
    return 0


def self_test() -> int:
    good = {
        "board": "esp32-div-v2",
        "touch": {"xMin": 250, "xMax": 3850, "yMin": 3850, "yMax": 250},
    }
    cases: list[tuple[str, object, bool]] = [
        ("valid V2 file", good, True),
        (
            "degenerate span",
            {"board": "cyd", "touch": {"xMin": 100, "xMax": 100, "yMin": 0, "yMax": 4000}},
            False,
        ),
        (
            "out of ADC range",
            {"board": "cyd", "touch": {"xMin": -5, "xMax": 4000, "yMin": 0, "yMax": 4000}},
            False,
        ),
        (
            "missing touch block",
            {"board": "cyd"},
            False,
        ),
        (
            "non-object",
            [],
            False,
        ),
    ]

    failures = 0
    for name, doc, expect_ok in cases:
        errors, _ = validate(doc)
        ok = not errors
        status = "ok" if ok == expect_ok else "FAIL"
        if ok != expect_ok:
            failures += 1
        print(f"self-test: {name}: {status}")
    print(f"self-test: {len(cases) - failures}/{len(cases)} passed")
    return 0 if failures == 0 else 1


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        description="Validate a SPECTRA touch-calibration settings file."
    )
    parser.add_argument("settings", nargs="?", help="path to settings.json")
    parser.add_argument(
        "--self-test", action="store_true", help="run built-in checks and exit"
    )
    args = parser.parse_args(argv)

    if args.self_test:
        return self_test()
    if not args.settings:
        parser.error("provide a settings file or --self-test")
    return check_file(args.settings)


if __name__ == "__main__":
    sys.exit(main())
