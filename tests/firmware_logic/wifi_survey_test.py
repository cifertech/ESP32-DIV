#!/usr/bin/env python3
"""Compile production Wi-Fi survey screens with synthetic scan results."""
from pathlib import Path
import subprocess
import tempfile
root=Path(__file__).resolve().parents[2]
s=(root/'ESP32-DIV/wifi.cpp').read_text()
a=s.index('namespace WifiSurvey {'); end='} // namespace WifiSurvey'; code=s[a:s.index(end,a)+len(end)]
sketch=(root/'ESP32-DIV/ESP32-DIV.ino').read_text()
assert sketch.count('runWifiSurvey(current_submenu_index == 5);') == 2
prefix=r'''
#include <cstdint>
#include <cstdarg>
#include <cstdio>
#include <cassert>
#include <string>
#include <vector>
#include "WifiSurvey.h"
#define TFT_BLACK 0
#define UI_TEXT 1
#define UI_WARN 2
#define UI_OK 3
#define TL_DATUM 0
#define BTN_LEFT 1
#define BTN_DOWN 2
#define BTN_RIGHT 3
#define min(a,b) ((a)<(b)?(a):(b))
#define WIFI_STA 1
struct String { std::string s; const char* c_str()const{return s.c_str();} };
struct Display { void setTextDatum(int){} void setTextSize(int){} void setTextFont(int){} void setTextColor(int,int){} void setCursor(int,int){} void print(const char*){} void printf(const char*,...){} void fillRect(int,int,int,int,int){} } tft;
void featureClearContent(int){} void drawStatusBar(float,bool){} float readBatteryVoltage(){return 4;}
void setTouchNavLabels(const char*,const char*,const char*,const char*,const char*){} void redrawTouchButtonBar(){} void delay(int){}
void pauseBackgroundRadioTasks(){} void setTouchButtonInputEnabled(bool){} void updateStatusBar(){} void maintainTouchNavBar(){}
int button=0; bool isButtonPressedEdge(int b){if(button==b){button=0;return true;}return false;}
struct Entry { const char* ssid; uint8_t mac[6]; int rssi; int channel; };
struct Radio { std::vector<Entry> entries; bool fail=false; int deletes=0, disconnects=0; void mode(int){} void disconnect(bool,bool){++disconnects;} void scanDelete(){++deletes;} int scanNetworks(bool async,bool hidden,bool passive,uint32_t dwell){assert(!async && hidden && !passive && dwell==120);return fail ? -2 : int(entries.size());} String SSID(int i){return {entries.at(i).ssid};} uint8_t* BSSID(int i){return entries.at(i).mac;} int RSSI(int i){return entries.at(i).rssi;} int channel(int i){return entries.at(i).channel;} } WiFi;
typedef int esp_err_t; static constexpr esp_err_t ESP_OK=0, ESP_FAIL=-1;
static constexpr int WIFI_SCAN_TYPE_ACTIVE=0;
struct wifi_scan_config_t { uint8_t* ssid; uint8_t channel; bool show_hidden; int scan_type; struct { struct {int min,max;} active; } scan_time; };
struct wifi_ap_record_t { uint8_t ssid[33]; uint8_t bssid[6]; int8_t rssi; };
static wifi_ap_record_t targeted[4]; static uint16_t targetedCount=0; static bool targetScanFail=false;
static esp_err_t esp_wifi_scan_start(wifi_scan_config_t* c,bool block){assert(c->ssid && c->channel==1 && block && c->scan_type==WIFI_SCAN_TYPE_ACTIVE && c->scan_time.active.min==100 && c->scan_time.active.max==300);return targetScanFail?ESP_FAIL:ESP_OK;}
static esp_err_t esp_wifi_scan_get_ap_num(uint16_t* n){*n=targetedCount;return ESP_OK;}
static esp_err_t esp_wifi_scan_get_ap_records(uint16_t* n,wifi_ap_record_t* out){for(int i=0;i<*n;i++)out[i]=targeted[i];return ESP_OK;}
static uint32_t wifiStaScanMsPerChannel(){return 120;}
'''
suffix=r'''
int main(){
 using namespace wifi_survey;
 Snapshot snap; uint8_t a[]={1,2,3,4,5,6}, b[]={1,2,3,4,5,7};
 snap.add("Network",a,-44,1); snap.add("Network",a,-30,1); assert(snap.duplicateCount()==0);
 snap.add("Network",b,-80,14); snap.add("",a,-70,0); snap.add("",b,-90,15);
 assert(snap.duplicateCount()==3 && snap.channels[0]==2 && snap.channels[13]==1 && !snap.duplicate(3));
 assert(snap.duplicateAt(0)==0 && snap.duplicateAt(2)==2 && snap.duplicateAt(3)==snap.count);
 for(int i=0;i<100;i++)snap.add("other",a,-99,6);
 assert(snap.count==64 && snap.total==105 && snap.channels[5]==100);
 WiFi.entries={{"A",{1,2,3,4,5,6},-40,1},{"A",{1,2,3,4,5,7},-50,6},{"B",{1,2,3,4,5,8},-70,14}};
 WifiSurvey::setup(true); button=BTN_LEFT; WifiSurvey::loop();
 assert(WifiSurvey::scanned && !WifiSurvey::failed && WifiSurvey::snapshot.duplicateCount()==2);
 button=BTN_DOWN; WifiSurvey::loop(); assert(WifiSurvey::selected==1);
 button=BTN_DOWN; WifiSurvey::loop(); assert(WifiSurvey::selected==0);
 strcpy((char*)targeted[0].ssid,"A"); memcpy(targeted[0].bssid,a,6); targeted[0].rssi=-42;
 strcpy((char*)targeted[1].ssid,"A"); memcpy(targeted[1].bssid,b,6); targeted[1].rssi=-63;
 strcpy((char*)targeted[2].ssid,"Other"); memcpy(targeted[2].bssid,a,6); targeted[2].rssi=-20; targetedCount=3;
 button=BTN_RIGHT; WifiSurvey::loop(); assert(WifiSurvey::verified && !WifiSurvey::verifyFailed);
 assert(WifiSurvey::verifiedBssids==2 && WifiSurvey::verifiedStrongestRssi==-42);
 targetScanFail=true; button=BTN_RIGHT; WifiSurvey::loop(); assert(WifiSurvey::verifyFailed);
 targetScanFail=false;
 WifiSurvey::setup(false); button=BTN_LEFT; WifiSurvey::loop(); assert(WifiSurvey::snapshot.channels[13]==1);
 WiFi.fail=true; button=BTN_LEFT; WifiSurvey::loop(); assert(WifiSurvey::failed && WifiSurvey::snapshot.count==0);
 int before=WiFi.disconnects; WifiSurvey::exit(); assert(WiFi.disconnects==before+1);
}
'''
with tempfile.TemporaryDirectory() as t:
 cpp=Path(t)/'test.cpp'; exe=Path(t)/'test'; cpp.write_text(prefix+code+suffix)
 subprocess.run(['g++','-std=c++17','-Wall','-Wextra','-Werror',f'-I{root/"ESP32-DIV"}',str(cpp),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
print('Wi-Fi survey: duplicates, channel counts, limits, controls and errors passed')
