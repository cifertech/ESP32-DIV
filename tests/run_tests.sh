#!/usr/bin/env bash
# Host test runner for the firmware helper headers.
# No ESP32 toolchain or hardware required: this compiles pure-C++ helpers
# shared with the firmware and checks their bounds/validation behaviour.
set -euo pipefail

cd "$(dirname "$0")"

CXX="${CXX:-g++}"
OUT="${OUT:-/tmp/spectra_tests}"

echo "== compiling host tests =="
"$CXX" -std=c++17 -O1 -g -Wall -Wextra -Werror \
  -I../ESP32-DIV \
  test_main.cpp ../ESP32-DIV/FoxHunt.cpp ../ESP32-DIV/I2cBus.cpp ../ESP32-DIV/OuiLookup.cpp ../ESP32-DIV/Eapol.cpp -o "$OUT"

echo "== running host tests =="
"$OUT"
