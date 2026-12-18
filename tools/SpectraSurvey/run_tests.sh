#!/usr/bin/env bash
# Host tests for the SpectraSurvey scheduler and a mock-Arduino compile
# smoke test of SpectraSurvey.ino. No ESP32 toolchain required.
set -euo pipefail
cd "$(dirname "$0")"

CXX="${CXX:-g++}"
OUT="${OUT:-/tmp/spectra_survey_tests}"

echo "== compiling survey host tests =="
"$CXX" -std=c++17 -O1 -g -Wall -Wextra -Werror \
  -I. -Iarduino_mock \
  test_survey.cpp -o "$OUT"

echo "== running survey host tests =="
"$OUT"
