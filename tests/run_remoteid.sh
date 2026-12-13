#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
"${CC:-cc}" -std=gnu11 -Wall -Wextra -Werror -c ESP32-DIV/src/opendroneid/opendroneid.c -o "$tmp/odid.o"
"${CXX:-g++}" -std=c++17 -Wall -Wextra -Werror -IESP32-DIV tests/firmware_logic/remoteid_test.cpp "$tmp/odid.o" -lm -o "$tmp/test"
"$tmp/test"
