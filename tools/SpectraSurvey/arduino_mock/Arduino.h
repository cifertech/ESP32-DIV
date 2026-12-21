#pragma once
// Arduino.h — mock Arduino core for host compilation of SpectraSurvey.ino.
//
// This is a test shim: it provides only the Arduino API surface the sketch
// uses (String, Serial, millis, delay). Serial output is captured in a
// buffer and the clock is test-controlled. It is NOT a general Arduino
// emulator and must not be used for firmware behaviour claims.

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

// The ESP32 Arduino core makes the WiFi API available through the sketch,
// so the shim does the same.
#include "WiFi.h"

// F() macro and flash-string helpers are no-ops on the host.
#ifndef F
#define F(x) (x)
#endif

// Minimal Arduino String replacement backed by std::string.
class String {
 public:
  String() = default;
  String(const char* s) : s_(s ? s : "") {}
  String(const std::string& s) : s_(s) {}

  void trim() {
    const char* ws = " \t\r\n";
    const size_t first = s_.find_first_not_of(ws);
    if (first == std::string::npos) {
      s_.clear();
      return;
    }
    const size_t last = s_.find_last_not_of(ws);
    s_ = s_.substr(first, last - first + 1);
  }

  bool isEmpty() const { return s_.empty(); }
  bool equalsIgnoreCase(const char* other) const {
    if (!other) return s_.empty();
    const size_t n = std::strlen(other);
    if (n != s_.size()) return false;
    for (size_t i = 0; i < n; i++) {
      if (std::tolower((unsigned char)s_[i]) !=
          std::tolower((unsigned char)other[i])) {
        return false;
      }
    }
    return true;
  }
  bool startsWith(const char* prefix) const {
    return prefix && s_.rfind(prefix, 0) == 0;
  }
  long toInt() const { return std::strtol(s_.c_str(), nullptr, 10); }

  String substring(size_t from) const {
    return from >= s_.size() ? String() : String(s_.substr(from));
  }

  const char* c_str() const { return s_.c_str(); }
  size_t length() const { return s_.size(); }

 private:
  std::string s_;
};

class MockSerial {
 public:
  void begin(unsigned long) {}
  void println() { out += "\n"; }
  void println(const char* s) { out += s ? s : ""; out += "\n"; }
  void println(const String& s) { println(s.c_str()); }
  void print(const char* s) { out += s ? s : ""; }
  void print(const String& s) { print(s.c_str()); }

  void printf(const char* fmt, ...) {
    char buf[512];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    out += buf;
  }

  int available() { return static_cast<int>(pending.size()); }

  String readStringUntil(char) {
    if (pending.empty()) return String();
    String s(pending.front());
    pending.erase(pending.begin());
    return s;
  }

  // Test hooks.
  std::string out;
  std::vector<std::string> pending;
};

extern MockSerial Serial;

// Test-controlled clock.
uint32_t millis();
void mockSetMillis(uint32_t value);
void mockAdvanceMillis(uint32_t delta);

// delay() is a no-op on the host: the sketch's delays are only for speed
// control on real hardware, and a real sleep would slow the tests.
inline void delay(uint32_t) {}
