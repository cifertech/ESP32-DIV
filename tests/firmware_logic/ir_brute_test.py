#!/usr/bin/env python3
"""Test the NEC command sweep with a mock transmitter and real UI logic."""
from pathlib import Path
import subprocess
import tempfile
root=Path(__file__).resolve().parents[2]
s=(root/'ESP32-DIV/ir.cpp').read_text(); a=s.index('namespace IRBruteForce {'); end='} // namespace IRBruteForce'; code=s[a:s.index(end,a)+len(end)]
assert (root/'ESP32-DIV/ESP32-DIV.ino').read_text().count('IRBruteForce::setup()')==2
prefix=r'''
#include <cstdint>
#include <vector>
#include <cassert>
#define IR_TX_PIN 1
#define FEATURE_BG 0
#define UI_TEXT 1
#define TL_DATUM 0
#define BTN_LEFT 1
#define BTN_DOWN 2
#define BTN_RIGHT 3
struct Display {void setTextDatum(int){} void setTextSize(int){} void setTextFont(int){}
 void setTextColor(int,int){} void setCursor(int,int){} void print(const char*){} void printf(const char*,...){} } tft;
struct IRsend {std::vector<uint32_t> sent; explicit IRsend(int){} void begin(){}
 uint32_t encodeNEC(uint16_t a,uint16_t c){return (a<<8)|c;}
 void sendNEC(uint32_t c,int bits){assert(bits==32);sent.push_back(c);}};
uint32_t clockMs=0; uint32_t millis(){return clockMs;} void delay(int n){clockMs+=n;}
void irClearBody(int){} float readBatteryVoltage(){return 4;} void drawStatusBar(float,bool){}
void setTouchNavLabels(const char*,const char*,const char*,const char*,const char*){}
void redrawTouchButtonBar(){} void updateStatusBar(){} void maintainTouchNavBar(){}
int button=0; bool isButtonPressedEdge(int n){if(button==n){button=0;return true;} return false;}
'''
suffix=r'''
int main(){
 IRBruteForce::setup(); IRBruteForce::loop(); assert(IRBruteForce::sender.sent.empty());
 button=BTN_RIGHT; IRBruteForce::loop(); assert(IRBruteForce::address==1);
 button=BTN_DOWN; IRBruteForce::loop(); assert(IRBruteForce::sender.sent.size()==1 && IRBruteForce::sender.sent[0]==0x100);
 IRBruteForce::loop(); assert(IRBruteForce::sender.sent.size()==1);
 button=BTN_DOWN; IRBruteForce::loop(); clockMs+=1000; IRBruteForce::loop(); assert(IRBruteForce::sender.sent.size()==1);
 button=BTN_DOWN; IRBruteForce::loop();
 while(IRBruteForce::running){clockMs+=350;IRBruteForce::loop();}
 assert(IRBruteForce::sender.sent.size()==257);
 for(unsigned i=0;i<256;i++) assert(IRBruteForce::sender.sent[i+1]==0x100+i);
 IRBruteForce::exit(); assert(!IRBruteForce::running);
}
'''
with tempfile.TemporaryDirectory() as temp:
 src=Path(temp)/'test.cpp';exe=Path(temp)/'test';src.write_text(prefix+code+'\n'+suffix)
 subprocess.run(['g++','-std=c++17','-Wall','-Wextra','-Werror',str(src),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
print('NEC IR Brute Force: address selection, start/stop, interval and 256 commands passed')
