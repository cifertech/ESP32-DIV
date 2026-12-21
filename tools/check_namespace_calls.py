#!/usr/bin/env python3
"""Check that every namespaced call in the .ino has a declaration.

Arduino concatenates the .ino and generates prototypes for free functions, but
it does NOT generate prototypes for calls into other namespaces. A call like
`subjammer::subjammerTeardown()` compiles only if a header declares that
namespace member. When one is missing the error is "'X' is not a member of 'Y'",
which reads like a missing definition even though the definition exists.

That is exactly what happened: subjammerTeardown() and jammingdetector::Teardown()
were defined in subghz.cpp inside their namespaces, called from the .ino, and
declared nowhere, so the sketch did not compile.

Usage:
    python3 tools/check_namespace_calls.py
    python3 tools/check_namespace_calls.py --self-test

Exit codes: 0 = all declared, 1 = missing declaration.
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "ESP32-DIV"
INO = SRC / "ESP32-DIV.ino"


def namespace_bodies(text: str) -> dict[str, str]:
    """Return {namespace: body} using brace matching, not a lazy regex.

    A lazy `namespace X { (.*?) }` regex stops at the first closing brace, so it
    misses members declared after the first function. That produced four false
    positives when this check was written by hand.
    """
    bodies: dict[str, str] = {}
    for m in re.finditer(r"\bnamespace\s+(\w+)\s*\{", text):
        name = m.group(1)
        start = m.end() - 1
        depth = 0
        for i in range(start, len(text)):
            ch = text[i]
            if ch == "{":
                depth += 1
            elif ch == "}":
                depth -= 1
                if depth == 0:
                    bodies.setdefault(name, "")
                    bodies[name] += text[start : i + 1] + "\n"
                    break
    return bodies


def calls_in_ino(text: str) -> set[tuple[str, str]]:
    return set(re.findall(r"\b(\w+)::(\w+)\s*\(", text))


def check(ino_text: str, header_text: str) -> list[str]:
    bodies = namespace_bodies(header_text)
    errors = []
    for ns, fn in sorted(calls_in_ino(ino_text)):
        body = bodies.get(ns)
        if body is None:
            errors.append(
                f"{ns}::{fn}(): namespace '{ns}' is not declared in any header"
            )
            continue
        if not re.search(rf"\b{fn}\s*\(", body):
            errors.append(
                f"{ns}::{fn}(): declared namespace exists but has no '{fn}' "
                f"member. Arduino does not generate prototypes for namespaced "
                f"calls, so this will not compile."
            )
    return errors


def self_test() -> int:
    failures = []
    ino = "void f() { ns::missing(); ns::present(); }"
    hdr = """
    namespace ns {
      void present();
      void exit();
    }
    """
    errs = check(ino, hdr)
    if not any("missing" in e for e in errs):
        failures.append("did not flag an undeclared namespace member")
    if any("present" in e for e in errs):
        failures.append("flagged a declared member")

    # A member declared after another function, past the first closing brace.
    hdr2 = """
    namespace a { void first(); void second(); }
    namespace b { void one(); }
    namespace b { void two(); }
    """
    errs2 = check("void g(){ b::two(); }", hdr2)
    if errs2:
        failures.append("missed b::two (brace matching is not working)")

    if failures:
        print("SELF-TEST FAILED:", file=sys.stderr)
        for f in failures:
            print("  " + f, file=sys.stderr)
        return 1
    print("OK: self-test passed")
    return 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args(argv)

    if args.self_test:
        return self_test()

    ino = INO.read_text(encoding="utf-8", errors="replace")
    headers = "".join(
        p.read_text(encoding="utf-8", errors="replace") for p in sorted(SRC.glob("*.h"))
    )
    errors = check(ino, headers)

    if errors:
        print(f"FAIL: {len(errors)} undeclared namespaced call(s)", file=sys.stderr)
        for e in errors:
            print("  " + e, file=sys.stderr)
        return 1

    n = len(calls_in_ino(ino))
    print(f"OK: all {n} namespaced calls in the sketch are declared")
    return 0


if __name__ == "__main__":
    sys.exit(main())
