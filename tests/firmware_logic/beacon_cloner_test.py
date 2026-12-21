#!/usr/bin/env python3
"""Run the production beacon-cloner screen against mock BLE and display APIs."""
from pathlib import Path
import subprocess
import tempfile
root = Path(__file__).resolve().parents[2]
text = (root/'ESP32-DIV/bluetooth.cpp').read_text()
a = text.index('namespace BeaconCloner {')
marker = '} // namespace BeaconCloner'
code = text[a:text.index(marker,a)+len(marker)]
sketch = (root/'ESP32-DIV/ESP32-DIV.ino').read_text()
assert sketch.count('runBeaconCloner();') == 2
prefix = r'''
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <cassert>
#include "IBeacon.h"
#define TFT_BLACK 0
#define UI_TEXT 1
#define TL_DATUM 0
#define BTN_LEFT 1
#define BTN_DOWN 2
#define BTN_RIGHT 3
#define BLE_GAP_CONN_MODE_NON 0
struct Display {
 void setTextDatum(int) {} void setTextSize(int) {} void setTextFont(int) {}
 void setTextColor(int,int) {} void setCursor(int,int) {}
 void print(const char*) {} void printf(const char*,...) {}
} tft;
void bleClearBody(int) {} void drawStatusBar(float,bool) {} float readBatteryVoltage(){return 4;}
void setTouchNavLabels(const char*,const char*,const char*,const char*,const char*) {}
void redrawTouchButtonBar() {} void pauseBackgroundRadioTasks() {}
void setTouchButtonInputEnabled(bool) {} void updateStatusBar() {} void maintainTouchNavBar() {}
void delay(int) {}
bool feature_exit_requested=false;
bool bleRequireStackOrExit(){return true;}
int edge=0;
bool isButtonPressedEdge(int b) { if (edge==b) {edge=0;return true;} return false; }
struct BLEAdvertisedDevice {
 std::string md;
 bool haveManufacturerData() const {return !md.empty();}
 std::string getManufacturerData() const {return md;}
};
struct BLEScanResults {
 std::vector<BLEAdvertisedDevice> devices;
 int getCount() const {return (int)devices.size();}
 BLEAdvertisedDevice getDevice(int i) {return devices.at(i);}
};
struct BLEScan {
 BLEScanResults results;
 void stop() {} void setAdvertisedDeviceCallbacks(void*) {} void clearResults() {}
 void setActiveScan(bool b) {assert(!b);}
 BLEScanResults start(int seconds, bool) {assert(seconds==4);return results;}
};
struct BLEAdvertisementData {
 std::string data; void setFlags(int) {}
 void setManufacturerData(const std::string& d) {data=d;}
};
struct BLEAdvertising {
 bool active=false; std::string data;
 void stop() {active=false;}
 void setAdvertisementType(int t) {assert(t==BLE_GAP_CONN_MODE_NON);}
 void setAdvertisementData(const BLEAdvertisementData& d) {data=d.data;}
 void setMinInterval(int) {} void setMaxInterval(int) {}
 bool start() {active=true;return true;}
};
struct BLEDevice {
 static BLEScan scan; static BLEAdvertising adv;
 static BLEScan* getScan(){return &scan;}
 static BLEAdvertising* getAdvertising(){return &adv;}
};
BLEScan BLEDevice::scan; BLEAdvertising BLEDevice::adv;
'''
suffix = r'''
int main() {
 uint8_t data[25]={0x4c,0,2,0x15};
 for(int i=4;i<25;i++) data[i]=(uint8_t)i;
 ibeacon::Data result{};
 assert(ibeacon::parse(data,25,result)); assert(ibeacon::major(result)==0x1415); assert(ibeacon::minor(result)==0x1617);
 for(size_t i=0;i<25;i++) assert(!ibeacon::parse(data,i,result));
 assert(!ibeacon::parse(nullptr,25,result)); data[3]=0x14; assert(!ibeacon::parse(data,25,result)); data[3]=0x15;
 std::string original((char*)data,25);
 BLEDevice::scan.results.devices.push_back({"not an ibeacon"});
 BLEDevice::scan.results.devices.push_back({original});
 BLEDevice::scan.results.devices.push_back({original});
 data[23]=99; std::string second((char*)data,25);
 BLEDevice::scan.results.devices.push_back({second});
 BeaconCloner::setup(); assert(!BLEDevice::adv.active);
 edge=BTN_LEFT; BeaconCloner::loop(); assert(BeaconCloner::count==2);
 edge=BTN_RIGHT; BeaconCloner::loop(); assert(BLEDevice::adv.active && BLEDevice::adv.data==original);
 edge=BTN_DOWN; BeaconCloner::loop(); assert(!BLEDevice::adv.active && BeaconCloner::selected==1);
 edge=BTN_RIGHT; BeaconCloner::loop(); assert(BLEDevice::adv.active && BLEDevice::adv.data==second);
 BeaconCloner::exit(); assert(!BLEDevice::adv.active);
}
'''
with tempfile.TemporaryDirectory() as tmp:
    src=Path(tmp)/'test.cpp'; exe=Path(tmp)/'test'
    src.write_text(prefix+code+'\n'+suffix)
    subprocess.run(['g++','-std=c++17','-Wall','-Wextra','-Werror',f'-I{root/"ESP32-DIV"}',str(src),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('Beacon Cloner: iBeacon parsing, scan, deduplication, clone and stop passed')
