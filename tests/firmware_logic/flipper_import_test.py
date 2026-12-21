#!/usr/bin/env python3
"""Run the production Flipper importer against a fake SD filesystem."""
from pathlib import Path
import subprocess
import tempfile
root = Path(__file__).resolve().parents[2]
text = (root / 'ESP32-DIV/ir.cpp').read_text()
start = text.index('struct ImportCounts {')
end = text.index('static void runUI() {', start)
code = text[start:end]
prefix = r'''
#include <cstdint>
#include <cstring>
#include <cstdio>
#include <string>
#include <map>
#include <cassert>
#include "FlipperIR.h"
#define FILE_READ 0
#define FILE_WRITE 1
static constexpr uint32_t IR_MAGIC = 0x31525249;
struct __attribute__((packed)) IrCaptureHeader {
 uint32_t magic; uint16_t version, khz, rawLen; uint8_t decodeType, reserved;
 uint16_t bits; uint64_t value; char name[16];
};
enum class decode_type_t { UNKNOWN = -1 };
std::map<std::string, std::string> files;
bool failWrite=false;
struct File {
 std::string path; size_t pos=0; bool ok=false, writeMode=false;
 explicit operator bool() const { return ok; }
 size_t size() const { return files[path].size(); }
 int available() const { return ok && pos < files[path].size(); }
 int read() { return available() ? (unsigned char)files[path][pos++] : -1; }
 size_t write(const uint8_t* data, size_t len) {
  if (failWrite) return 0;
  files[path].append((const char*)data,len); return len;
 }
 void close() {}
};
struct FS {
 bool exists(const char* p) { return files.count(p) != 0; }
 File open(const char* p, int mode) {
   if (mode==FILE_READ && !exists(p)) return {};
   if (mode==FILE_WRITE) files[p]="";
   return {p,0,true,mode==FILE_WRITE};
 }
 void remove(const char* p) { files.erase(p); }
} SD;
bool cardAvailable = true;
bool isSDCardAvailable() { return cardAvailable; }
'''
suffix = r'''
int main() {
 const char* input = "Filetype: IR signals file\nVersion: 1\n#\n"
 "name: Power\ntype: raw\nfrequency: 38000\nduty_cycle: 0.33\ndata: 9000 4500 560\n"
 "#\nname: Parsed\ntype: parsed\nprotocol: NEC\naddress: 00 00 00 00\ncommand: 00 00 00 00\n"
 "#\nname: Vol\ntype: raw\nfrequency: 40000\ndata: 500 600";
 files["/ir/import.ir"]=input;
 files["/ir/ir_import_0000.bin"]="existing";
 auto r=importFlipperRaw();
 assert(r.imported==2 && r.skipped==1 && r.errors==0);
 assert(files["/ir/ir_import_0000.bin"]=="existing");
 auto bin=files["/ir/ir_import_0001.bin"];
 assert(bin.size()==sizeof(IrCaptureHeader)+6);
 IrCaptureHeader h; memcpy(&h,bin.data(),sizeof(h));
 assert(h.magic==IR_MAGIC && h.khz==38 && h.rawLen==3 && !strcmp(h.name,"Power"));
 uint16_t timings[3]; memcpy(timings,bin.data()+sizeof(h),sizeof(timings));
 assert(timings[0]==9000 && timings[1]==4500 && timings[2]==560);
 files.clear(); files["/ir/import.ir"]="Filetype: wrong\nVersion: 1\n";
 r=importFlipperRaw(); assert(r.errors>0 && !r.imported);
 files.clear(); files["/ir/import.ir"]=input; failWrite=true;
 r=importFlipperRaw(); assert(!r.imported && r.errors==2 && r.skipped==1);
 assert(files.count("/ir/ir_import_0000.bin")==0);
 files.clear(); files["/ir/import.ir"]=std::string(262145,'x'); failWrite=false;
 r=importFlipperRaw(); assert(r.errors==1 && !r.imported);
 cardAvailable=false; r=importFlipperRaw(); assert(r.errors==1);
}
'''
with tempfile.TemporaryDirectory() as tmp:
    src = Path(tmp) / 'test.cpp'
    src.write_text(prefix + code + suffix)
    exe = Path(tmp) / 'test'
    subprocess.run(['g++','-std=c++17','-Wall','-Wextra','-Werror',f'-I{root / "ESP32-DIV"}',str(src),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('Flipper raw importer: valid records, skipped parsed, collisions, failures and limits passed')
