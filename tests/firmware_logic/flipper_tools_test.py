#!/usr/bin/env python3
"""Compile the actual Flipper screens and BLE payload parser with mock radios."""
from pathlib import Path
import subprocess
import tempfile
root = Path(__file__).resolve().parents[2]
source = (root / 'ESP32-DIV/bluetooth.cpp').read_text()
start = source.index('namespace FlipperTools {')
end = source.index('} // namespace FlipperTools', start) + len('} // namespace FlipperTools')
sketch = (root / 'ESP32-DIV/ESP32-DIV.ino').read_text()
assert sketch.count('runFlipperTool(current_submenu_index == 2);') == 2
prefix = r'''
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <cassert>
#include "FlipperBle.h"
#define TFT_BLACK 0
#define UI_TEXT 1
#define TL_DATUM 0
#define BTN_LEFT 1
#define BTN_RIGHT 2
#define BLE_GAP_CONN_MODE_NON 0
struct Display { void setTextDatum(int){} void setTextSize(int){} void setTextFont(int){} void setTextColor(int,int){} void setCursor(int,int){} void print(const char*){} void printf(const char*,...){} } tft;
void bleClearBody(int){} void drawStatusBar(float,bool){} float readBatteryVoltage(){return 4;}
void setTouchNavLabels(const char*,const char*,const char*,const char*,const char*){} void redrawTouchButtonBar(){}
void pauseBackgroundRadioTasks(){} void setTouchButtonInputEnabled(bool){} void updateStatusBar(){} void maintainTouchNavBar(){} void delay(int){}
bool feature_exit_requested=false; bool bleRequireStackOrExit(){return true;}
int edge=0; bool isButtonPressedEdge(int b){if(edge==b){edge=0;return true;}return false;}
struct BLEAdvertisedDevice { std::vector<uint8_t> data; int rssi; uint8_t* getPayload(){return data.data();} size_t getPayloadLength(){return data.size();} int getRSSI(){return rssi;} };
struct BLEScanResults {std::vector<BLEAdvertisedDevice> devices; int getCount(){return devices.size();} BLEAdvertisedDevice getDevice(int i){return devices.at(i);}};
struct BLEScan { BLEScanResults results; void stop(){} void setAdvertisedDeviceCallbacks(void*){} void clearResults(){} void setActiveScan(bool b){assert(!b);} BLEScanResults start(int n,bool){assert(n==4);return results;} };
struct BLEAdvertisementData { std::string data; void addData(const std::string& s){data+=s;} };
struct BLEAdvertising { bool active=false; std::string data; void stop(){active=false;} void setAdvertisementType(int t){assert(t==0);} void setAdvertisementData(const BLEAdvertisementData& a){data=a.data;} void setMinInterval(int){} void setMaxInterval(int){} bool start(){active=true;return true;} };
struct BLEDevice {static BLEScan scan; static BLEAdvertising adv; static BLEScan* getScan(){return &scan;} static BLEAdvertising* getAdvertising(){return &adv;}};
BLEScan BLEDevice::scan; BLEAdvertising BLEDevice::adv;
'''
suffix = r'''
int main(){
 const uint8_t valid[]={2,1,6,3,3,0x82,0x30};
 assert(flipper_ble::hasSignature(valid,sizeof(valid)));
 assert(!flipper_ble::hasSignature(nullptr,7));
 for(size_t i=0;i<sizeof(valid);++i) assert(!flipper_ble::hasSignature(valid,i));
 const uint8_t wrong[]={3,3,0x82,0x31}; assert(!flipper_ble::hasSignature(wrong,sizeof(wrong)));
 const uint8_t malformed[]={9,3,0x82,0x30}; assert(!flipper_ble::hasSignature(malformed,sizeof(malformed)));
 BLEDevice::scan.results.devices={{{2,1,6,3,3,0x81,0x30},-72},{{3,3,0x83,0x30},-42},{{3,3,0x84,0x30},-20}};
 FlipperTools::setup(true); assert(!BLEDevice::adv.active);
 edge=BTN_LEFT; FlipperTools::loop(); assert(FlipperTools::found==2 && FlipperTools::strongest==-42); FlipperTools::exit();
 FlipperTools::setup(false); edge=BTN_RIGHT; FlipperTools::loop();
 assert(BLEDevice::adv.active && flipper_ble::hasSignature((const uint8_t*)BLEDevice::adv.data.data(),BLEDevice::adv.data.size()));
 edge=BTN_LEFT; FlipperTools::loop(); assert(!BLEDevice::adv.active && FlipperTools::selected==1);
 edge=BTN_RIGHT; FlipperTools::loop(); assert(BLEDevice::adv.active); FlipperTools::exit(); assert(!BLEDevice::adv.active);
}
'''
with tempfile.TemporaryDirectory() as temp:
    cpp = Path(temp)/'test.cpp'; exe = Path(temp)/'test'
    cpp.write_text(prefix + source[start:end] + suffix)
    subprocess.run(['g++','-std=c++17','-Wall','-Wextra','-Werror',f'-I{root/"ESP32-DIV"}',str(cpp),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('Flipper tools: bounded parser, scan, broadcast, selection and cleanup passed')
