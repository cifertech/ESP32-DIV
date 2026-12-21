#!/usr/bin/env python3
"""Check that every menu array matches its declared size.

The submenu tables in the sketch are plain C arrays:

    static constexpr int WIFI_PAGE1_FEATURES = 4;
    const char *wifi_page1_items[WIFI_PAGE1_FEATURES] = { ... };
    const unsigned char *wifi_page1_icons[WIFI_PAGE1_FEATURES] = { ... };

C silently allows fewer initialisers than the declared size -- the rest become
null pointers -- and rejects *more*, but only when the array is compiled, and
only for that one board profile. A null label draws a blank menu row, and a
null icon dereferences to a crash in `tft.drawBitmap`, so the failure shows up
as a garbled or blank screen rather than an error.

This catches it at the source level: the count of strings in each initialiser
must equal its declared size. It is the check that would have caught adding a
menu entry without bumping the constant, which is exactly the mistake made
when Fox Hunt was added.
"""

import re
import sys
from pathlib import Path

SKETCH = Path(__file__).resolve().parent.parent / "ESP32-DIV" / "ESP32-DIV.ino"


def strip_comments(text: str) -> str:
    """Remove // and /* */ comments so commented-out entries do not count."""
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    text = re.sub(r"//[^\n]*", "", text)
    return text


def parse_declared_sizes(src: str) -> dict:
    """Map identifier -> integer value for `[const int|constexpr int] X = 4;`."""
    sizes = {}
    for m in re.finditer(
        r"(?:static\s+)?(?:const\s+|constexpr\s+)?int\s+(\w+)\s*=\s*(\d+)\s*;", src
    ):
        sizes[m.group(1)] = int(m.group(2))
    return sizes


def brace_block(src: str, start: int) -> str:
    """Return the text between the first '{' at or after start and its match."""
    open_at = src.find("{", start)
    if open_at == -1:
        return ""
    depth = 0
    for i in range(open_at, len(src)):
        if src[i] == "{":
            depth += 1
        elif src[i] == "}":
            depth -= 1
            if depth == 0:
                return src[open_at + 1 : i]
    return ""


def count_entries(body: str, is_strings: bool) -> int:
    """Count initialiser elements, ignoring nested braces (array of bitmaps)."""
    if is_strings:
        return len(re.findall(r'"(?:[^"\\]|\\.)*"', body))
    # Icon arrays list bare identifiers; count top-level commas + 1.
    stripped = body.strip()
    if not stripped:
        return 0
    depth = 0
    count = 1
    for ch in body:
        if ch == "{":
            depth += 1
        elif ch == "}":
            depth -= 1
        elif ch == "," and depth == 0:
            count += 1
    return count


def main() -> int:
    if not SKETCH.is_file():
        print(f"error: sketch not found at {SKETCH}")
        return 1

    src = strip_comments(SKETCH.read_text(encoding="utf-8", errors="replace"))
    sizes = parse_declared_sizes(src)

    # Every array whose size is one of the declared constants.
    pattern = re.compile(
        r"(?:const\s+)?(?:char|unsigned\s+char)\s*\*\s*(\w+)\s*\[\s*(\w+)\s*\]\s*="
    )

    failures = []
    checked = 0

    for m in pattern.finditer(src):
        name, size_ref = m.group(1), m.group(2)
        if size_ref not in sizes:
            continue  # not one of our constants; skip
        declared = sizes[size_ref]
        body = brace_block(src, m.end())
        is_strings = "char *" in m.group(0) and "unsigned" not in m.group(0)
        actual = count_entries(body, is_strings)
        checked += 1

        if actual != declared:
            kind = "more" if actual > declared else "fewer"
            failures.append(
                f"{name}[{size_ref}]: {actual} entries but {size_ref} = {declared} "
                f"({kind}); "
                + (
                    "extra entries are discarded by the compiler"
                    if actual > declared
                    else "missing entries become null pointers"
                )
            )

    if checked == 0:
        print("error: no menu arrays found; the parser is stale")
        return 1

    if failures:
        print(f"FAIL: {len(failures)} menu array(s) disagree with their declared size")
        for f in failures:
            print(f"  - {f}")
        return 1

    print(f"OK: {checked} menu arrays match their declared sizes")
    return 0


if __name__ == "__main__":
    sys.exit(main())
