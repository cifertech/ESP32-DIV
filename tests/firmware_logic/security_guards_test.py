#!/usr/bin/env python3
"""Regression guards for disabled unsafe services and secret display."""
from pathlib import Path
root = Path(__file__).resolve().parents[2]
wifi = (root / 'ESP32-DIV/wifi.cpp').read_text()
gps = (root / 'ESP32-DIV/gps.cpp').read_text()
keyboard = (root / 'ESP32-DIV/KeyboardUI.cpp').read_text()
start = wifi.index('void performWebOTAUpdate() {')
end = wifi.index('\nvoid updateSetup()', start)
ota = wifi[start:end]
assert 'Web OTA disabled' in ota
for unsafe in ('server.on(', 'Update.begin(', 'WiFi.begin('):
    assert unsafe not in ota
assert 'setInsecure(' not in gps.replace('previous upload used setInsecure()', '')
start = gps.index('static void wardPerformWigleUpload(')
end = gps.index('static void wardPrintCsvGpsPrefix', start)
upload = gps[start:end]
assert 'Upload disabled' in upload
for unsafe in ('WiFiClientSecure', '.connect(', 'wardBuildBasicAuth('):
    assert unsafe not in upload
assert 's_wigTok[0] ? "(hidden)"' in gps
assert 's_wigPass[0] ? "(hidden)"' in gps
assert 'cfg.maskInput = sensitive;' in gps
assert 'cfg.maskInput = !required;' in wifi
assert "if (maskInput)" in keyboard and "displayed += '*'" in keyboard
print('Security guards: unsafe OTA and WiGLE upload disabled; sensitive display masked')
