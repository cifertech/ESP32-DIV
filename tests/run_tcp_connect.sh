#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")/.."
tmp="$(mktemp -d)"
trap 'rm -rf "$tmp"' EXIT
"${CXX:-g++}" -std=c++17 -Wall -Wextra -Werror -IESP32-DIV tests/firmware_logic/tcp_connect_test.cpp -o "$tmp/test"
"$tmp/test"
