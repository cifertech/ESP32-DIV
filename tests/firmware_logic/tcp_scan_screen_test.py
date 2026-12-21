#!/usr/bin/env python3
"""Exercise the production TCP scanner screen with simulated Wi-Fi and probes."""
from pathlib import Path
import subprocess
import tempfile
root = Path(__file__).resolve().parents[2]
source = (root / 'ESP32-DIV/wifi.cpp').read_text()
start = source.index('namespace TcpPortScan {')
end = source.index('} // namespace TcpPortScan', start) + len('} // namespace TcpPortScan')
sketch = (root / 'ESP32-DIV/ESP32-DIV.ino').read_text()
assert 'runToolsFeature(idx, TcpPortScan::setup, TcpPortScan::loop)' in sketch
prefix = r'''
#include <cstdint>
#include <cassert>
#include <string>
#define UI_BG 0
#define UI_TEXT 1
#define TL_DATUM 0
#define BTN_LEFT 1
#define WL_CONNECTED 3
struct String { std::string s; String(const char* p=""): s(p) {} };
struct IPAddress {
 uint8_t bytes[4]{};
 bool fromString(const String& s) { if(s.s != "192.0.2.5") return false; bytes[0]=192; bytes[1]=0; bytes[2]=2; bytes[3]=5; return true; }
 uint8_t operator[](int i) const { return bytes[i]; }
 explicit operator uint32_t() const { return 1; }
 String toString() const { return "192.0.2.5"; }
};
struct Display { void fillScreen(int) {} void setTextDatum(int) {} void setTextSize(int) {} void setTextFont(int) {} void setTextColor(int,int) {} void setCursor(int,int) {} void print(const char*) {} void print(const String&) {} template<class... T> void printf(const char*,T...) {} } tft;
struct WiFiType { int state = WL_CONNECTED; int status() { return state; } } WiFi;
struct OnScreenKeyboardConfig { const char *titleLine1,*titleLine2,*backLabel,*middleLabel,*okLabel,*emptyErrorMsg; int maxLen,buttonsY; bool requireNonEmpty; };
struct OnScreenKeyboardResult { bool accepted; String text; } answer{true,"192.0.2.5"};
void osKeyboardUseStandardLayout(OnScreenKeyboardConfig&) {}
OnScreenKeyboardResult showOnScreenKeyboard(const OnScreenKeyboardConfig&,const char*) { return answer; }
bool feature_exit_requested = false, pressed = false;
bool isButtonPressed(int) { return pressed; }
bool featureHasTouchNavBar() { return true; }
void setTouchNavLabels(const char*,const char*,const char*,const char*,const char*) {}
void redrawTouchButtonBar() {} void maintainTouchNavBar() {} void resetTouchNavHeldState() {}
void updateStatusBar() {} void drawStatusBar(float,bool) {} float readBatteryVoltage() { return 4; } void delay(int) {}
namespace tcp_connect_scan { enum class Result { Open,NotOpen,Error }; int calls=0; Result probe(uint32_t, uint16_t port, uint32_t ms) { assert(ms==250); ++calls; if(port==80) return Result::Open; if(port==443) return Result::Error; return Result::NotOpen; } }
'''
tests = r'''
int main() {
 using namespace TcpPortScan;
 WiFi.state=0; setup(); assert(!scanning); loop(); assert(tcp_connect_scan::calls==0);
 WiFi.state=WL_CONNECTED; answer={true,"bad"}; setup(); assert(!scanning);
 answer={false,""}; feature_exit_requested=false; setup(); assert(feature_exit_requested);
 answer={true,"192.0.2.5"}; feature_exit_requested=false; setup(); assert(scanning);
 for(int i=0;i<20;i++) loop();
 assert(!scanning && index==20 && found==1 && openPorts[0]==80 && errors==1);
 assert(tcp_connect_scan::calls==20);
 setup(); loop(); pressed=true; loop(); assert(feature_exit_requested && !scanning); pressed=false;
 feature_exit_requested=false; setup(); WiFi.state=0; loop(); assert(!scanning);
}
'''
with tempfile.TemporaryDirectory() as d:
    cpp = Path(d)/'test.cpp'; exe = Path(d)/'test'
    cpp.write_text(prefix + source[start:end] + tests)
    subprocess.run(['g++','-std=c++17','-Wall','-Wextra','-Werror',str(cpp),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('TCP scanner screen: connection, validation, scan, exit and disconnect passed')
