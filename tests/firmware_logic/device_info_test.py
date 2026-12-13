#!/usr/bin/env python3
"""Compile and exercise the actual Device Info screen with host stand-ins."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
sketch = (root / 'ESP32-DIV/ESP32-DIV.ino').read_text()
assert '"Device Info"' in sketch
assert 'case TOOLS_IDX_INFO:' in sketch
assert 'runToolsFeature(idx, DeviceInfo::setup, DeviceInfo::loop)' in sketch
screen = sketch[sketch.index('namespace DeviceInfo {'):sketch.index('} // namespace DeviceInfo') + len('} // namespace DeviceInfo')]
prefix = r'''
#include <cmath>
#include <cstdint>
#include <cstdarg>
#include <cstdio>
#include <string>
using std::isfinite;
#define ESP32DIV_VERSION "test-version"
#define ESP32DIV_BOARD_NAME "test-board"
#define UI_BG 0
#define UI_TEXT 1
#define TL_DATUM 0
#define BTN_SELECT 1
#define BTN_LEFT 2
uint32_t now = 0;
uint32_t millis() { return now; }
void delay(int n) { now += n; }
float voltage = -1;
float readBatteryVoltage() { return voltage; }
float readInternalTemperature() { return 30.5f; }
float currentBatteryVoltage;
bool feature_exit_requested = false, selectDown = false, leftDown = false, touch = true;
bool isButtonPressed(int b) { return b == BTN_SELECT ? selectDown : leftDown; }
bool featureHasTouchNavBar() { return touch; }
void maintainTouchNavBar() {}
void setTouchNavLabels(const char*, const char*, const char*, const char*, const char*) {}
void redrawTouchButtonBar() {}
void updateStatusBar() {}
void drawStatusBar(float, bool) {}
struct Display {
  std::string text;
  void fillScreen(int) {}
  void fillRect(int, int, int, int, int) {}
  void setTextDatum(int) {}
  void setTextSize(int) {}
  void setTextFont(int) {}
  void setTextColor(int, int) {}
  void setCursor(int, int) {}
  void print(const char* s) { text += s; text += '\n'; }
  void printf(const char* fmt, ...) {
    char buf[128]; va_list args; va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args); va_end(args); print(buf);
  }
} tft;
struct System {
  const char* getChipModel() { return "test-chip"; }
  int getCpuFreqMHz() { return 240; }
  int getFreeHeap() { return 12345; }
} ESP;
'''
suffix = r'''
#include <cassert>
int main() {
  selectDown = true;
  DeviceInfo::setup();
  assert(tft.text.find("test-version") != std::string::npos);
  assert(tft.text.find("test-chip") != std::string::npos);
  assert(tft.text.find("Free heap: 12345 bytes") != std::string::npos);
  assert(tft.text.find("Battery: unavailable") != std::string::npos);
  DeviceInfo::loop(); assert(!feature_exit_requested);
  selectDown = false; DeviceInfo::loop();
  voltage = 3.8f; now += 2000; DeviceInfo::loop();
#if ESP32DIV_HAS_FUEL_GAUGE
  assert(tft.text.find("Battery: ~3.80 V (est.)") != std::string::npos);
#else
  assert(tft.text.find("Battery: 3.80 V") != std::string::npos);
#endif
  selectDown = true; DeviceInfo::loop(); assert(feature_exit_requested);
  feature_exit_requested = false; selectDown = false;
  DeviceInfo::setup(); DeviceInfo::loop();
  leftDown = true; DeviceInfo::loop(); assert(feature_exit_requested);
}
'''
with tempfile.TemporaryDirectory() as tmp:
    src = Path(tmp) / 'test.cpp'
    src.write_text(prefix + screen + suffix)
    for gauge in (0, 1):
        exe = Path(tmp) / f'test{gauge}'
        subprocess.run(['g++', '-std=c++17', '-Wall', '-Wextra', '-Werror',
                        f'-DESP32DIV_HAS_FUEL_GAUGE={gauge}', str(src), '-o', str(exe)], check=True)
        subprocess.run([str(exe)], check=True)
print('Device Info: both battery paths, refresh and exit checks passed')
