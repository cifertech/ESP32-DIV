#!/usr/bin/env python3
"""Check that each .cpp includes the project header declaring what it uses.

The failure this exists for: `displayWiFiDetails()` in `wifi.cpp` called
`oui::shortenForDisplay()`, but `wifi.cpp` did not `#include "OuiLookup.h"`.
Every host test passed, because the tests compile their own translation units
and never build `wifi.cpp` at all. Only the three-board CI matrix caught it, in
a two-and-a-half minute round trip:

    wifi.cpp:2506:5: error: 'oui' has not been declared

That is the general shape of the problem: local checks verify logic, CI
verifies linkage, and nothing in between noticed a missing include.

This tool reads each .cpp, collects the namespaced calls it makes
(`oui::`, `i2cbus::`, `foxhunt::`, ...), finds which project header declares
each namespace, and requires that header -- or a header that includes it -- to
appear in that .cpp's include list.

Scope is deliberately narrow: only namespaces declared in ESP32-DIV/*.h are
considered, so `std::` and library namespaces are ignored. Transitive includes
are followed one level, which covers the usual "included via utils.h" pattern
without pretending to be a C++ preprocessor.

Usage:
    python3 tools/check_cpp_includes.py
    python3 tools/check_cpp_includes.py --self-test
"""

from __future__ import annotations

import argparse
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
SRC = ROOT / "ESP32-DIV"


def namespace_declarations(headers: dict[str, str]) -> dict[str, list[str]]:
    """Map namespace -> every header basename that declares it.

    A list, not a single owner: this project has duplicate headers. config.h
    says it was "merged from bleconfig.h", yet bleconfig.h is still present and
    both declare `BleScan`. Picking one arbitrarily reported two files that
    compile fine, because they reach the other copy. A namespace counts as
    satisfied if *any* declaring header is reachable.
    """
    owners: dict[str, list[str]] = {}
    for name, text in headers.items():
        for m in re.finditer(r"\bnamespace\s+(\w+)\s*\{", text):
            owners.setdefault(m.group(1), [])
            if name not in owners[m.group(1)]:
                owners[m.group(1)].append(name)
    return owners


def includes_of(text: str) -> set[str]:
    """Project headers this file includes, as basenames."""
    found = set()
    for m in re.finditer(r'^\s*#\s*include\s+"([^"]+)"', text, flags=re.M):
        found.add(Path(m.group(1)).name)
    return found


def calls_of(text: str) -> set[str]:
    """Namespaces this file calls into, ignoring comments and string literals."""
    # Strip line comments, block comments and string literals so a namespace
    # mentioned in prose or a format string is not mistaken for a call.
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    text = re.sub(r"//[^\n]*", "", text)
    text = re.sub(r'"(?:[^"\\]|\\.)*"', '""', text)
    return {m.group(1) for m in re.finditer(r"\b(\w+)::\w+\s*\(", text)}


def check(sources: dict[str, str], headers: dict[str, str]) -> list[str]:
    owner = namespace_declarations(headers)
    # One level of transitivity: utils.h may include OuiLookup.h.
    includes_of_header = {
        name: includes_of(text) for name, text in headers.items()
    }

    def close_over(seed: set[str]) -> set[str]:
        """Follow includes transitively.

        One level was not enough: utils.cpp calls BleScan:: and reaches its
        declaration through config.h -> bleconfig.h, two hops. Stopping at one
        hop reported two files that compile perfectly well, which is the
        fastest way to get a checker deleted.
        """
        seen = set(seed)
        frontier = set(seed)
        while frontier:
            nxt: set[str] = set()
            for inc in frontier:
                for dep in includes_of_header.get(inc, set()):
                    if dep not in seen:
                        seen.add(dep)
                        nxt.add(dep)
            frontier = nxt
        return seen

    problems: list[str] = []
    for src_name, text in sorted(sources.items()):
        if src_name.endswith(".h"):
            continue
        reachable = close_over(includes_of(text))

        for ns in sorted(calls_of(text)):
            if ns not in owner:
                continue                      # std::, library namespaces
            declaring = owner[ns]
            if not any(d in reachable for d in declaring):
                problems.append(
                    f"{src_name}: calls {ns}:: but includes none of "
                    f"{', '.join(sorted(declaring))} (which declare it)"
                )
    return problems


def collect() -> tuple[dict[str, str], dict[str, str]]:
    sources = {
        p.name: p.read_text(encoding="utf-8", errors="replace")
        for p in sorted(SRC.glob("*.cpp"))
    }
    headers = {
        p.name: p.read_text(encoding="utf-8", errors="replace")
        for p in sorted(SRC.glob("*.h"))
    }
    return sources, headers


def self_test() -> int:
    failures = []

    hdr = {
        "Own.h": "namespace own { void thing(); }",
        "Wrapper.h": '#include "Own.h"\n',
    }

    # Missing include is the bug this tool exists for.
    if not check({"a.cpp": "void f(){ own::thing(); }"}, hdr):
        failures.append("did not flag a missing include")

    # Direct include is fine.
    if check({"a.cpp": '#include "Own.h"\nvoid f(){ own::thing(); }'}, hdr):
        failures.append("flagged a direct include")

    # Included via another project header is fine.
    if check({"a.cpp": '#include "Wrapper.h"\nvoid f(){ own::thing(); }'}, hdr):
        failures.append("flagged a transitive include")

    # std:: and library namespaces must be ignored.
    if check({"a.cpp": '#include <algorithm>\nvoid f(){ std::sort(1,2); }'}, hdr):
        failures.append("flagged std:: as a project namespace")

    # A namespace mentioned in a comment or string is not a call.
    if check({"a.cpp": "// own::thing() in prose\nconst char* s = \"own::thing()\";"}, hdr):
        failures.append("mistook a comment or string for a call")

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

    sources, headers = collect()
    problems = check(sources, headers)

    if problems:
        print(f"FAIL: {len(problems)} .cpp file(s) missing an include", file=sys.stderr)
        for p in problems:
            print("  " + p, file=sys.stderr)
        print(
            "\n  Each of these compiles locally on the host and fails only in CI,\n"
            "  which is the slowest possible way to find out.",
            file=sys.stderr,
        )
        return 1

    checked = sum(1 for p in sources if any(
        ns in namespace_declarations(headers) for ns in calls_of(sources[p])
    ))
    print(f"OK: {checked} .cpp file(s) include the headers they call into")
    return 0


if __name__ == "__main__":
    sys.exit(main())
