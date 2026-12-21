#!/usr/bin/env python3
"""Exercise production IR macro code with a mock display, radio and SD card."""
from pathlib import Path
import subprocess
import tempfile
root = Path(__file__).resolve().parents[2]
text = (root / 'ESP32-DIV/ir.cpp').read_text()
a = text.index('namespace IRMacroSequencer {')
end = '} // namespace IRMacroSequencer'
code = text[a:text.index(end, a) + len(end)]
sketch = (root / 'ESP32-DIV/ESP32-DIV.ino').read_text()
assert sketch.count('IRMacroSequencer::setup()') == 2
prefix = r'''
#include <cstdint>
#include <string>
#include <map>
#include <set>
#include <vector>
#include <cassert>
#include "IrMacro.h"
#define FILE_READ 0
#define FEATURE_BG 0
#define UI_TEXT 1
#define TL_DATUM 0
#define BTN_SELECT 1
#define BTN_LEFT 2
struct String {
 std::string s;
 String(const char* v):s(v) {}
 String operator+(const char* v) const { String t(s.c_str()); t.s += v; return t; }
};
std::map<std::string,std::string> files;
std::set<std::string> captures;
struct File {
 std::string path; size_t pos=0; bool ok=false;
 explicit operator bool() const { return ok; }
 size_t size() const { return files[path].size(); }
 bool available() const { return ok && pos<files[path].size(); }
 int read() { return available() ? (unsigned char)files[path][pos++] : -1; }
 void close() {}
};
struct SDStub {
 File open(const char* p, int) { return {p,0,files.count(p)!=0}; }
} SD;
bool isSDCardAvailable() { return true; }
namespace IRSavedProfile {
 struct IrCaptureHeader { uint16_t rawLen=2, khz=38; };
 uint16_t txRaw[512];
 bool readHeader(const String& p, IrCaptureHeader&) { return captures.count(p.s); }
 bool readRaw(const String& p, const IrCaptureHeader&, uint16_t*) { return captures.count(p.s); }
 struct Sender { int sends=0; void begin() {} void sendRaw(uint16_t*, uint16_t, uint16_t) { sends++; } } irsend;
}
struct Display {
 std::string output;
 void setTextDatum(int) {} void setTextSize(int) {} void setTextFont(int) {}
 void setTextColor(int,int) {} void setCursor(int,int) {}
 void print(const char* s) { output+=s; output+='\n'; }
 void printf(const char*,...) {}
} tft;
uint32_t tick=0;
uint32_t millis() { return tick; }
void delay(int t) { tick+=t; }
bool selected=false, left=false, feature_exit_requested=false;
bool isButtonPressed(int b) { return b==BTN_SELECT ? selected : left; }
void updateStatusBar() {} void maintainTouchNavBar() {}
bool featureHasTouchNavBar() { return true; }
void irClearBody(int) {} float readBatteryVoltage() { return 4; }
void drawStatusBar(float,bool) {}
void setTouchNavLabels(const char*,const char*,const char*,const char*,const char*) {}
void redrawTouchButtonBar() {}
'''
suffix = r'''
int main() {
 ir_macro::Step step{};
 assert(ir_macro::parseLine("  # note",step)==ir_macro::LineResult::Empty);
 assert(ir_macro::parseLine("ir_0000.bin 60000 # ok",step)==ir_macro::LineResult::Step);
 assert(step.delayMs==60000);
 for (const char* s: {"../ir_foo.bin 2", "ir_../foo.bin 2", "ir_.bin 2", "ir_x.bin -1", "ir_x.bin 60001", "ir_x.bin 99999999999999999", "ir_x.bin 5junk", "ir_x.bin", "ir_x.txt 1", "ir_x.bin 1 other"})
   assert(ir_macro::parseLine(s,step)==ir_macro::LineResult::Invalid);
 files["/ir/macro.txt"] = "# macro\nir_0000.bin 100\nir_0001.bin 0";
 captures={"/ir/ir_0000.bin", "/ir/ir_0001.bin"};
 selected=true; IRMacroSequencer::setup(); IRMacroSequencer::loop();
 assert(IRSavedProfile::irsend.sends==0); // entry press is not a start
 selected=false; IRMacroSequencer::loop(); selected=true; IRMacroSequencer::loop();
 assert(IRSavedProfile::irsend.sends==1);
 selected=false; IRMacroSequencer::loop(); tick+=50; IRMacroSequencer::loop();
 assert(IRSavedProfile::irsend.sends==1); tick+=60; IRMacroSequencer::loop();
 assert(IRSavedProfile::irsend.sends==2);
 // An invalid later record prevents all sends, not just the bad step.
 captures.erase("/ir/ir_0001.bin"); IRMacroSequencer::setup();
 selected=false; IRMacroSequencer::loop(); selected=true; IRMacroSequencer::loop();
 assert(IRSavedProfile::irsend.sends==2);
 // Cancel in the interval prevents the remaining send.
 captures.insert("/ir/ir_0001.bin"); selected=false; left=false; feature_exit_requested=false;
 IRMacroSequencer::setup(); IRMacroSequencer::loop(); selected=true; IRMacroSequencer::loop();
 assert(IRSavedProfile::irsend.sends==3); left=true; IRMacroSequencer::loop();
 tick+=1000; assert(feature_exit_requested && IRSavedProfile::irsend.sends==3);
 // Too many steps and overlong files are refused.
 files["/ir/macro.txt"]=""; for(int i=0;i<17;i++) files["/ir/macro.txt"]+="ir_0000.bin 0\n";
 assert(!IRMacroSequencer::loadMacro());
 files["/ir/macro.txt"]=std::string(4097,'x'); assert(!IRMacroSequencer::loadMacro());
}
'''
with tempfile.TemporaryDirectory() as tmp:
    src = Path(tmp) / 'test.cpp'
    src.write_text(prefix + code + '\n' + suffix)
    exe = Path(tmp) / 'test'
    subprocess.run(['g++', '-std=c++17', '-Wall', '-Wextra', '-Werror', f'-I{root / "ESP32-DIV"}', str(src), '-o', str(exe)], check=True)
    subprocess.run([str(exe)], check=True)
print('IR macro: validation, preflight, start, timing, cancellation and bounds passed')
