#!/usr/bin/env python3
"""Extract the real credential-storage functions from ESP32-DIV/wifi.cpp and
compile/run them against an in-memory EEPROM with real address semantics.

This catches EEPROM layout regressions (such as a credential record
overlapping the count byte) against the actual firmware source, without
needing the ESP32 toolchain.

Run: python3 tests/firmware_logic/eeprom_test.py
"""

from __future__ import annotations

import re
import subprocess
import sys
import tempfile
from pathlib import Path

REPO = Path(__file__).resolve().parent.parent.parent
WIFI = REPO / "ESP32-DIV" / "wifi.cpp"

# Functions to extract, with their terminating marker.
WANTED = [
    ("void saveCredential(String username, String password, String ssid) {", "static bool cpMountSD()"),
    ("void deleteCredential(int index) {", "void clearAllCredentials()"),
    ("void clearAllCredentials() {", "static void cpDrawCloneFrame"),
]

HEADER = r'''
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <string>
typedef uint8_t byte;
class String {
 public:
  std::string s;
  String() {}
  String(const char* c) : s(c?c:"") {}
  String(const std::string& v) : s(v) {}
  String(int v) : s(std::to_string(v)) {}
  String(unsigned v) : s(std::to_string(v)) {}
  const char* c_str() const { return s.c_str(); }
  size_t length() const { return s.size(); }
};
inline String operator+(const String& a, const String& b){ String r; r.s=a.s+b.s; return r; }
inline String operator+(const String& a, const char* b){ String r; r.s=a.s+(b?b:""); return r; }
inline String operator+(const char* a, const String& b){ String r; r.s=(a?a:"")+b.s; return r; }
inline String operator+(const String& a, int b){ return a + String(b); }
struct SerialT { void println(const String&){} void println(const char*){} void printf(const char*,...){} };
static SerialT Serial;

static uint8_t g_eeprom[1440];
struct EepromMock {
  uint8_t read(int a){ return g_eeprom[a]; }
  void write(int a, uint8_t v){ g_eeprom[a] = v; }
  template<class T> void put(int a, const T& v){ std::memcpy(&g_eeprom[a], &v, sizeof(T)); }
  template<class T> void get(int a, T& v){ std::memcpy(&v, &g_eeprom[a], sizeof(T)); }
  void commit(){}
};
static EepromMock EEPROM;
#include "WifiHelpers.h"

struct Credential { char username[16]; char password[16]; char ssid[32]; };
'''

MAIN = r'''
int main(){
  static_assert(MAX_CREDS == 19, "MAX_CREDS must be 19");
  static_assert(CRED_ADDR + MAX_CREDS * CRED_SIZE == COUNT_ADDR,
                "credential area must end exactly at the counter");
  if (CRED_ADDR + 20 * CRED_SIZE <= COUNT_ADDR) return 1;

  // Fill exactly MAX_CREDS records; the counter must track each save and no
  // record may overwrite it.
  g_eeprom[COUNT_ADDR] = 0;
  for (int i = 0; i < MAX_CREDS; i++) {
    saveCredential("user", "pass", "net");
    if (g_eeprom[COUNT_ADDR] != i + 1) return 2;
  }
  // The next save is refused and leaves the count intact.
  saveCredential("user", "pass", "net");
  if (g_eeprom[COUNT_ADDR] != MAX_CREDS) return 3;

  // A garbage count (255, as from erased flash) must not write past the
  // credential area.
  g_eeprom[COUNT_ADDR] = 255;
  saveCredential("user", "pass", "net");
  if (g_eeprom[COUNT_ADDR] != 255) return 4;
  if (g_eeprom[COUNT_ADDR + 1] != 0) return 5;

  // Out-of-range delete is a no-op; a valid delete decrements the count.
  g_eeprom[COUNT_ADDR] = 3;
  deleteCredential(99);
  if (g_eeprom[COUNT_ADDR] != 3) return 6;
  deleteCredential(0);
  if (g_eeprom[COUNT_ADDR] != 2) return 7;

  // clearAllCredentials() zeroes the 4-byte counter and every record slot,
  // but nothing past the counter.
  g_eeprom[COUNT_ADDR + 4] = 0xAB;
  clearAllCredentials();
  if (g_eeprom[COUNT_ADDR + 4] != 0xAB) return 8;
  for (int i = CRED_ADDR + 18 * CRED_SIZE; i < COUNT_ADDR; i++) {
    if (g_eeprom[i] != 0) return 9;
  }
  return 0;
}
'''


def extract_source() -> str:
    src = WIFI.read_text(encoding="utf-8")
    # Pull the MAX_CREDS definition block so the test uses the real values.
    defs = re.search(
        r"#define EEPROM_SIZE.*?#define MAX_CREDS[^\n]*\n", src, re.S
    )
    if not defs:
        raise SystemExit("could not find EEPROM layout defines in wifi.cpp")

    pieces = [defs.group(0)]
    for start, end in WANTED:
        i = src.index(start)
        j = src.index(end, i)
        pieces.append(src[i:j])
    return "\n".join(pieces)


def main() -> int:
    bom = ""
    source = HEADER + bom + "\n" + extract_source() + "\n" + MAIN

    with tempfile.TemporaryDirectory() as tmp:
        path = Path(tmp) / "eeprom_extract.cpp"
        path.write_text(source, encoding="utf-8")
        binary = Path(tmp) / "eeprom_extract"
        compile_proc = subprocess.run(
            [
                "g++", "-std=c++17", "-Wall", "-Wextra",
                f"-I{REPO / 'ESP32-DIV'}",
                str(path), "-o", str(binary),
            ],
            capture_output=True,
            text=True,
        )
        if compile_proc.returncode != 0:
            print("FAIL: extracted firmware code did not compile:", file=sys.stderr)
            print(compile_proc.stderr[:4000], file=sys.stderr)
            return 1
        run = subprocess.run([str(binary)], capture_output=True, text=True)
        if run.returncode != 0:
            print(f"FAIL: EEPROM behaviour check returned {run.returncode}",
                  file=sys.stderr)
            return 1

    print("EEPROM layout and credential storage: all checks passed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
