#!/usr/bin/env bash
# Type-check ESP32-DIV/FoxHuntScreen.cpp on the host.
#
# The screen needs esp_wifi.h and the project display stack, so it cannot be
# compiled directly here. tests/firmware_logic/foxhunt_screen_compile.cpp
# supplies stand-ins; this script strips the real #includes (they name headers
# that only exist for the ESP32 toolchain) into a generated copy and compiles.
set -euo pipefail
cd "$(dirname "$0")/.."

GEN="tests/firmware_logic/foxhunt_screen_under_test.inc"
trap 'rm -f "$GEN"' EXIT

# Drop the #include lines that name ESP32-only headers. FoxHunt.h is a plain
# C++ header and must stay: it is the interface being type-checked against.
grep -v '^#include' ESP32-DIV/FoxHuntScreen.cpp > "$GEN"
# The stand-ins provide <cstring>; snprintf still needs <cstdio>.
sed -i '1i #include <cstdio>' "$GEN"

"${CXX:-g++}" -std=c++17 -fsyntax-only -Wall -Wextra -Werror \
  -IESP32-DIV \
  tests/firmware_logic/foxhunt_screen_compile.cpp

echo "fox hunt screen type-checks"
