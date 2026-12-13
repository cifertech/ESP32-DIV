#!/usr/bin/env bash
# Run every host-side check in the repository.
#
# These are host checks only: no ESP32 toolchain, no hardware, no radio.
# Passing them does not validate firmware behaviour on a device.
set -uo pipefail
cd "$(dirname "$0")/.."

failures=0
run() {
  local name="$1"
  shift
  echo
  echo "━━━ $name ━━━"
  if "$@"; then
    echo "PASS: $name"
  else
    echo "FAIL: $name"
    failures=$((failures + 1))
  fi
}

run "C++ firmware helpers" ./tests/run_tests.sh
run "Touch mapping + deauth guard (extracted shapes)" \
  g++ -std=c++17 -O1 -Wall -Wextra -Werror -IESP32-DIV \
  tests/firmware_logic/touch_deauth.cpp -o /tmp/spectra_touch_deauth
run "Touch mapping + deauth guard (run)" /tmp/spectra_touch_deauth
run "Battery sentinel (extracted from utils.cpp)" \
  python3 tests/firmware_logic/extract_test.py
run "EEPROM layout (extracted from wifi.cpp)" \
  python3 tests/firmware_logic/eeprom_test.py
run "SpectraSurvey scheduler + mock sketch" ./tools/SpectraSurvey/run_tests.sh
run "Python tools" python3 -m unittest tests.test_tools
run "Dashboard server" python3 -m unittest tests.test_web_server
run "Device preview (module)" node tests/js/device_preview_test.mjs
run "Device preview (single file)" node tests/js/single_file_preview_test.mjs

echo
if command -v python3 >/dev/null; then
  run "LLM red-team pipeline" bash -c \
    'cd integrations/llm-redteam && python3 -m unittest discover -s tests'
fi

echo
echo "══════════════════════════════════════"
if [ "$failures" -eq 0 ]; then
  echo "All host checks passed."
else
  echo "$failures check group(s) failed."
fi
exit "$failures"
