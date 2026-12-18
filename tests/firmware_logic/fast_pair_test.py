#!/usr/bin/env python3
"""Exercise the production Fast Pair advertisement builder with mock random."""
from pathlib import Path
import subprocess
import tempfile
root=Path(__file__).resolve().parents[2]
s=(root/'ESP32-DIV/bluetooth.cpp').read_text()
a=s.index('bool generateGoogleAdvPacket(')
b=s.index('\nBLEAdvertisementData getAdvertismentData()',a)
prefix=r'''
#include <cstdint>
#include <cstring>
#include <string>
#include <cassert>
const uint8_t GOOGLE_ADV_SIZE=14;
const uint8_t GOOGLE_ADV_TEMPLATE[GOOGLE_ADV_SIZE]={3,3,0x2c,0xfe,6,0x16,0x2c,0xfe,0,0xb7,0x27,2,0x0a,0};
int choice=0; long random(long n){return n==6?choice:0;}
struct BLEAdvertisementData {std::string data; void addData(const std::string& x){data+=x;}};
'''
suffix=r'''
int main(){
 const uint8_t ids[][3]={{0x47,0,0},{0x92,0xbb,0xbd},{0x82,0x1f,0x66},{0xf5,0x24,0x94},{0x71,0x8f,0xa4},{0xcd,0x82,0x56}};
 for(choice=0;choice<6;++choice){BLEAdvertisementData d;assert(generateGoogleAdvPacket(d));assert(d.data.size()==14);assert(memcmp(d.data.data()+8,ids[choice],3)==0);assert((uint8_t)d.data[6]==0x2c && (uint8_t)d.data[7]==0xfe);}
}
'''
with tempfile.TemporaryDirectory() as t:
 cpp=Path(t)/'test.cpp'; exe=Path(t)/'test'; cpp.write_text(prefix+s[a:b]+suffix)
 subprocess.run(['g++','-std=c++17','-Wall','-Wextra','-Werror',str(cpp),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
print('Fast Pair advertisement: six model IDs and service layout passed')
