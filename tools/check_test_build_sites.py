#!/usr/bin/env python3
"""Check that every place which builds tests/test_main.cpp builds it the same way.

`tests/test_main.cpp` is compiled in two places:

  tests/run_tests.sh                        (local + the "All host checks" job)
  .github/workflows/host-tests.yml          (AddressSanitizer + UBSan step)

and they are written out by hand. When Fox Hunt added a second translation
unit (`ESP32-DIV/FoxHunt.cpp`, for `foxhunt::parseMac`), only the shell script
was updated. The workflow still compiled `test_main.cpp` alone, so it linked
against a symbol that did not exist, and CI failed on a file nobody had
touched -- while the same tests passed locally.

That is a class of bug, not an incident: any new .cpp pulled in by the tests
has to be added in both places, and forgetting one is invisible until CI runs.

This tool parses both build sites, extracts the source files each passes to the
compiler besides the test file, and requires the sets to match. It also
requires any .cpp in ESP32-DIV/ that the tests reference to exist.
"""

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
RUN_TESTS = ROOT / "tests" / "run_tests.sh"
WORKFLOW = ROOT / ".github" / "workflows" / "host-tests.yml"
TEST_MAIN = "tests/test_main.cpp"
TEST_MAIN_BASE = "test_main.cpp"   # run_tests.sh cds into tests/ and uses this

# A source file that the test build needs, e.g. ESP32-DIV/SomeFile.cpp
SOURCE_RE = re.compile(r"(?:\.\./)?[\w./-]*ESP32-DIV/[\w.-]+\.cpp")


def read(path: Path) -> str:
    if not path.is_file():
        print(f"error: {path.relative_to(ROOT)} not found")
        raise SystemExit(1)
    return path.read_text(encoding="utf-8")


def join_continuations(text: str) -> str:
    """Collapse shell `\\`-newline continuations into single logical lines."""
    return re.sub(r"\\\s*\n\s*", " ", text)


def sources_for(text: str, marker: str) -> set:
    """Return the ESP32-DIV .cpp files on any logical line containing marker."""
    found = set()
    for line in join_continuations(text).splitlines():
        if marker not in line:
            continue
        for m in SOURCE_RE.finditer(line):
            found.add(m.group(0).replace("../", ""))
    return found


def main() -> int:
    script = read(RUN_TESTS)
    workflow = read(WORKFLOW)

    # Both sites compile the test file; collect the extra sources each one adds.
    if TEST_MAIN_BASE not in script:
        print(f"error: {RUN_TESTS.relative_to(ROOT)} no longer builds {TEST_MAIN_BASE}")
        return 1
    if TEST_MAIN not in workflow:
        print(f"error: {WORKFLOW.relative_to(ROOT)} no longer builds {TEST_MAIN}")
        return 1

    script_sources = sources_for(script, TEST_MAIN_BASE)
    workflow_sources = sources_for(workflow, TEST_MAIN)

    failures = []

    missing_in_workflow = script_sources - workflow_sources
    missing_in_script = workflow_sources - script_sources

    for name in sorted(missing_in_workflow):
        failures.append(f"{name} is built by tests/run_tests.sh but not by the sanitizer step")
    for name in sorted(missing_in_script):
        failures.append(f"{name} is built by the sanitizer step but not by tests/run_tests.sh")

    for name in sorted(script_sources | workflow_sources):
        if not (ROOT / name).is_file():
            failures.append(f"{name} is referenced by a test build site but does not exist")

    # Every non-test .cpp in the sketch that defines something the tests call
    # should be listed; this cannot infer that, but it can report which ones
    # are currently wired in, so a reader knows what the expected set is.
    if failures:
        print(f"FAIL: {len(failures)} problem(s) with the test build sites")
        for f in failures:
            print(f"  - {f}")
        return 1

    listed = ", ".join(sorted(script_sources)) or "(none)"
    print(f"OK: both test build sites use the same sources: {listed}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
