#!/usr/bin/env python3
"""Exercise Tools section implementations using extracted production code and mocks."""
from pathlib import Path
import subprocess
import tempfile

root = Path(__file__).resolve().parents[2]
sketch = (root / 'ESP32-DIV/ESP32-DIV.ino').read_text()
wifi = (root / 'ESP32-DIV/wifi.cpp').read_text()

def section(source, name):
    start = source.index('namespace ' + name + ' {')
    endmarker = '} // namespace ' + name
    return source[start:source.index(endmarker, start) + len(endmarker)]

for name in ('ButtonChecker', 'WifiSetup'):
    assert f'runToolsFeature(idx, {name}::setup, {name}::loop)' in sketch

prefix = r'''
#include <cstdint>
#include <cstdarg>
#include <cstdio>
#include <string>
#include <vector>
#include <cassert>
#define HAS_PCF8574_BUTTONS 1
#define UI_BG 0
#define UI_TEXT 1
#define TL_DATUM 0
#define BTN_UP 0
#define BTN_DOWN 1
#define BTN_LEFT 2
#define BTN_RIGHT 3
#define BTN_SELECT 4
#define WIFI_STA 1
#define WL_CONNECTED 3
struct String {
  std::string s;
  String(const char* c=""):s(c) {}
  size_t length() const { return s.size(); }
  const char* c_str() const { return s.c_str(); }
  String& operator=(const char* c) { s=c; return *this; }
};
uint32_t ticks = 0;
uint32_t millis() { return ticks; }
void delay(int n) { ticks += n; }
bool feature_exit_requested = false;
bool phys[5]{}, touch[5]{};
bool isPhysicalButtonPressed(int b) { return phys[b]; }
bool isTouchNavButtonPressed(int b) { return touch[b]; }
bool isButtonPressed(int b) { return phys[b] || touch[b]; }
int getPcf8574Address() { return 0x20; }
bool featureHasTouchNavBar() { return true; }
void maintainTouchNavBar() {}
void setTouchNavLabels(const char*, const char*, const char*, const char*, const char*) {}
void redrawTouchButtonBar() {}
void resetTouchNavHeldState() {}
void updateStatusBar() {}
float readBatteryVoltage() { return 4; }
void drawStatusBar(float, bool) {}
struct Display {
 std::string text;
 void fillScreen(int) {} void fillRect(int,int,int,int,int) {}
 void setTextDatum(int) {} void setTextSize(int) {} void setTextFont(int) {}
 void setTextColor(int,int) {} void setCursor(int,int) {}
 void print(const char* s) { text += s; text += '\n'; }
 void print(const String& s) { print(s.c_str()); }
 void printf(const char* f, ...) { char buf[150]; va_list a; va_start(a,f); vsnprintf(buf,sizeof(buf),f,a); va_end(a); print(buf); }
} tft;
struct OnScreenKeyboardConfig {
 const char *titleLine1, *titleLine2; uint8_t maxLen; int buttonsY;
 const char *backLabel,*middleLabel,*okLabel; bool maskInput, requireNonEmpty; const char* emptyErrorMsg;
};
struct OnScreenKeyboardResult { String text; bool accepted; bool cancelled; };
std::vector<OnScreenKeyboardResult> prompts;
void osKeyboardUseStandardLayout(OnScreenKeyboardConfig&) {}
OnScreenKeyboardResult showOnScreenKeyboard(const OnScreenKeyboardConfig&, const String&) {
 assert(!prompts.empty()); auto r = prompts.front(); prompts.erase(prompts.begin()); return r;
}
struct IP { String toString() { return "192.0.2.1"; } };
struct Radio {
 int state = 0, begins=0, disconnects=0, persistentCalls=0;
 std::string ssid, pass; bool open=false;
 void persistent(bool b) { assert(!b); persistentCalls++; }
 void mode(int) {} void disconnect(bool,bool) { disconnects++; state=0; }
 void begin(const char* s,const char* p) { begins++; ssid=s; open=!p; pass=p?p:""; }
 int status() { return state; } IP localIP() { return {}; }
} WiFi;
void pauseBackgroundRadioTasks() {}
'''
suffix = r'''
int main() {
 // Entry select is ignored until released, and all five inputs are observable.
 phys[BTN_SELECT]=true; ButtonChecker::setup(); ButtonChecker::loop(); ticks+=2500;
 ButtonChecker::loop(); assert(!feature_exit_requested);
 phys[BTN_SELECT]=false; ButtonChecker::loop();
 for (int i=0;i<5;i++) { phys[i]=true; touch[i]=true; ButtonChecker::loop(); phys[i]=false; touch[i]=false; ButtonChecker::loop(); }
 assert(tft.text.find("UP      DOWN / DOWN") != std::string::npos);
 touch[BTN_SELECT]=true; ButtonChecker::loop(); ticks+=1900; ButtonChecker::loop();
 assert(!feature_exit_requested); ticks+=100; ButtonChecker::loop(); assert(feature_exit_requested);
 touch[BTN_SELECT]=false; feature_exit_requested=false;
 // Cancel and invalid password do not touch the radio.
 prompts={{"",false,true}}; WifiSetup::setup(); assert(feature_exit_requested); assert(WiFi.begins==0);
 feature_exit_requested=false;
 prompts={{"net",true,false},{"bad",true,false}}; WifiSetup::setup(); assert(WiFi.begins==0);
 assert(tft.text.find("Password must be 8-63 chars")!=std::string::npos);
 // Open network and successful connection leave the session connected on exit.
 prompts={{"net",true,false},{"",true,false}}; WifiSetup::setup();
 assert(WiFi.begins==1 && WiFi.ssid=="net" && WiFi.open && WiFi.persistentCalls==1);
 WifiSetup::loop(); WiFi.state=WL_CONNECTED; WifiSetup::loop();
 assert(tft.text.find("192.0.2.1")!=std::string::npos);
 int d=WiFi.disconnects; phys[BTN_LEFT]=true; WifiSetup::loop();
 assert(feature_exit_requested && WiFi.disconnects==d);
 phys[BTN_LEFT]=false; feature_exit_requested=false;
 // Secured connection times out safely; exit while connecting cancels it.
 prompts={{"secure",true,false},{"password1",true,false}}; WifiSetup::setup();
 assert(WiFi.pass=="password1"); WifiSetup::loop(); ticks+=20000; WifiSetup::loop();
 assert(tft.text.find("Connection timed out")!=std::string::npos);
 prompts={{"secure",true,false},{"password1",true,false}}; WifiSetup::setup();
 WifiSetup::loop(); d=WiFi.disconnects; phys[BTN_LEFT]=true; WifiSetup::loop();
 assert(feature_exit_requested && WiFi.disconnects==d+1);
}
'''
with tempfile.TemporaryDirectory() as tmp:
    src = Path(tmp) / 'test.cpp'
    src.write_text(prefix + section(sketch, 'ButtonChecker') + '\n' + section(wifi, 'WifiSetup') + suffix)
    exe = Path(tmp) / 'test'
    subprocess.run(['g++', '-std=c++17', '-Wall', '-Wextra', '-Werror', str(src), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
print('Tools screens: button states, exit, WiFi cancel, open, secured and timeout passed')
