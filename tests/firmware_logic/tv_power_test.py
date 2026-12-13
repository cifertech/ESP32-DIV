#!/usr/bin/env python3
"""Test the production TV sweep UI and imported code table using mock IR."""
from pathlib import Path
import subprocess
import tempfile
root = Path(__file__).resolve().parents[2]
source = (root/'ESP32-DIV/ir.cpp').read_text()
a=source.index('namespace IRTvPowerSweep {')
marker='} // namespace IRTvPowerSweep'
code=source[a:source.index(marker,a)+len(marker)]
sketch=(root/'ESP32-DIV/ESP32-DIV.ino').read_text()
assert sketch.count('IRTvPowerSweep::setup()')==2
prefix=r'''
#include <cassert>
#include <cstdint>
#include <vector>
#include "TvCodes.h"
#define IR_TX_PIN 1
#define FEATURE_BG 0
#define UI_TEXT 1
#define TL_DATUM 0
#define BTN_LEFT 1
#define BTN_RIGHT 2
struct Display {void setTextDatum(int){} void setTextSize(int){} void setTextFont(int){}
 void setTextColor(int,int){} void setCursor(int,int){} void print(const char*){} void printf(const char*,...){} } tft;
struct IRsend {
 int sent=0; explicit IRsend(int){} void begin(){}
 void sendNEC(uint64_t,int){sent++;} void sendSAMSUNG(uint64_t,int){sent++;} void sendSony(uint64_t,int){sent++;}
};
uint32_t clockMs=0; uint32_t millis(){return clockMs;} void delay(int n){clockMs+=n;}
void irClearBody(int){} float readBatteryVoltage(){return 4;} void drawStatusBar(float,bool){}
void setTouchNavLabels(const char*,const char*,const char*,const char*,const char*){}
void redrawTouchButtonBar(){} void updateStatusBar(){} void maintainTouchNavBar(){}
int button=0; bool isButtonPressedEdge(int n){if(button==n){button=0;return true;} return false;}
'''
suffix=r'''
int main(){
 assert(tv_codes::count==54);
 for(size_t i=0;i<tv_codes::count;i++){
   auto c=tv_codes::codes[i]; assert(c.label && c.label[0]);
   if(c.protocol==tv_codes::Protocol::Sony) assert(c.bits==12||c.bits==15||c.bits==20);
   else assert(c.bits==32);
 }
 IRTvPowerSweep::setup(); IRTvPowerSweep::loop(); assert(IRTvPowerSweep::sender.sent==0);
 button=BTN_RIGHT; IRTvPowerSweep::loop(); assert(IRTvPowerSweep::sender.sent==1);
 IRTvPowerSweep::loop(); assert(IRTvPowerSweep::sender.sent==1);
 button=BTN_LEFT; IRTvPowerSweep::loop(); clockMs+=1000; IRTvPowerSweep::loop();
 assert(IRTvPowerSweep::sender.sent==1 && !IRTvPowerSweep::running);
 button=BTN_RIGHT; IRTvPowerSweep::loop();
 while(IRTvPowerSweep::running){ clockMs+=400; IRTvPowerSweep::loop(); }
 assert(IRTvPowerSweep::sender.sent==55 && IRTvPowerSweep::next==tv_codes::count);
 IRTvPowerSweep::exit(); assert(!IRTvPowerSweep::running);
}
'''
with tempfile.TemporaryDirectory() as temp:
 src=Path(temp)/'test.cpp'; exe=Path(temp)/'test'; src.write_text(prefix+code+'\n'+suffix)
 subprocess.run(['g++','-std=c++17','-Wall','-Wextra','-Werror',f'-I{root/"ESP32-DIV"}',str(src),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
print('TV-B-Gone: imported table, explicit start, interval, stop, and end passed')
