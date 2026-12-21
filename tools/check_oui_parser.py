#!/usr/bin/env python3
"""Validate ESP32-DIV's OUI parser against a real IEEE registry export.

The firmware looks up vendor names in `/oui.csv` on the SD card. That file is
not shipped in this repository (it is ~3.6 MB, changes quarterly, and is
redistributed under IEEE's terms), so the host tests use hand-written lines.
Hand-written lines do not prove the parser handles the real file.

This tool compiles the actual parser (`ESP32-DIV/OuiLookup.cpp`) with a small
driver and runs every line of a supplied CSV through it, reporting how many
parsed and which ones did not. Point it at any registry export:

    python3 tools/check_oui_parser.py ~/oui.csv

Exit status is non-zero if the parser rejects a well-formed MA-L row, so a
regression in the quoting or truncation rules fails here instead of on a
device showing the wrong manufacturer.

Without an argument it checks the sample fixture in tests/data/oui_sample.csv,
which covers the quoting cases but is not the full registry.
"""

from __future__ import annotations

import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
PARSER = ROOT / "ESP32-DIV" / "OuiLookup.cpp"
SAMPLE = ROOT / "tests" / "data" / "oui_sample.csv"

# Counts fields the same way the firmware must: quoted commas do not split.
def split_csv(line: str) -> list[str]:
    fields: list[str] = []
    cur: list[str] = []
    in_quotes = False
    i = 0
    while i < len(line):
        c = line[i]
        if in_quotes:
            if c == '"':
                if i + 1 < len(line) and line[i + 1] == '"':
                    cur.append('"')
                    i += 1
                else:
                    in_quotes = False
            else:
                cur.append(c)
        elif c == '"':
            in_quotes = True
        elif c == ",":
            fields.append("".join(cur))
            cur = []
        elif c in "\r\n":
            break
        else:
            cur.append(c)
        i += 1
    fields.append("".join(cur))
    return fields


def expected_ma_l_rows(path: Path) -> int:
    """How many lines the parser should accept: MA-L rows with 6 hex digits."""
    total = 0
    for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
        if not line.strip():
            continue
        f = split_csv(line)
        if len(f) < 3:
            continue
        if f[0].upper() != "MA-L":
            continue
        if len(f[1]) != 6 or any(c not in "0123456789abcdefABCDEF" for c in f[1]):
            continue
        total += 1
    return total


DRIVER = r"""
#include "OuiLookup.h"
#include <cstdio>
#include <cstring>
int main(int argc, char** argv) {
  if (argc < 2) { printf("usage: driver <csv>\n"); return 2; }
  FILE* f = fopen(argv[1], "r");
  if (!f) { printf("cannot open %s\n", argv[1]); return 2; }
  char line[1024];
  long rows = 0, parsed = 0, truncated = 0;
  uint32_t p;
  char name[oui::kNameMax];
  while (fgets(line, sizeof line, f)) {
    rows++;
    if (oui::parseCsvLine(line, p, name, sizeof name, true)) {
      parsed++;
      // A name that fills the buffer means it was truncated; reported so a
      // rising count is visible rather than silently dropping detail.
      if (strlen(name) == oui::kNameMax - 1) truncated++;
    }
  }
  fclose(f);
  printf("%ld %ld %ld\n", rows, parsed, truncated);
  return 0;
}
"""


def build_and_run(csv: Path) -> tuple[int, int, int]:
    with tempfile.TemporaryDirectory() as tmp:
        drv = Path(tmp) / "driver.cpp"
        exe = Path(tmp) / "driver"
        drv.write_text(DRIVER, encoding="utf-8")
        subprocess.run(
            [
                "g++", "-std=c++17", "-O1", "-Wall", "-Wextra", "-Werror",
                f"-I{ROOT / 'ESP32-DIV'}",
                str(drv), str(PARSER), "-o", str(exe),
            ],
            check=True,
            capture_output=True,
        )
        out = subprocess.run([str(exe), str(csv)], check=True,
                             capture_output=True, text=True).stdout.split()
    return int(out[0]), int(out[1]), int(out[2])


def main() -> int:
    if not PARSER.is_file():
        print(f"error: parser not found at {PARSER}")
        return 1

    full_registry = len(sys.argv) > 1
    csv = Path(sys.argv[1]) if full_registry else SAMPLE
    if not csv.is_file():
        print(f"error: CSV not found at {csv}")
        return 1

    rows, parsed, truncated = build_and_run(csv)
    want = expected_ma_l_rows(csv)

    print(f"file: {csv}")
    print(f"rows read: {rows}, parsed as MA-L: {parsed}, name truncated: {truncated}")
    print(f"expected MA-L rows: {want}")

    if parsed != want:
        print(f"FAIL: parser accepted {parsed} rows, expected {want}")
        print("  A mismatch means the quoting or truncation rules disagree with")
        print("  the registry format. Check quoted names containing commas first.")
        return 1

    if truncated:
        pct = 100.0 * truncated / max(want, 1)
        print(f"note: {truncated} names ({pct:.1f}%) exceed {32} chars and are "
              f"truncated; raise oui::kNameMax if that matters on screen")

    scope = "full registry" if full_registry else "sample fixture"
    print(f"OK: parser agrees with a Python field-splitter on all rows ({scope})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
