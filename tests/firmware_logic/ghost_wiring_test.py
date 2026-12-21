#!/usr/bin/env python3
"""Guard Ghost Detector and Patrol Scan menu/radio lifecycle wiring."""
from pathlib import Path

root = Path(__file__).resolve().parents[2]
sketch = (root / "ESP32-DIV/ESP32-DIV.ino").read_text()
module = (root / "ESP32-DIV/WifiExtra.cpp").read_text()
header = (root / "ESP32-DIV/WifiExtra.h").read_text()

patrol = (root / "ESP32-DIV/Patrol.cpp").read_text()

checks = {
    "third Wi-Fi page count includes Ghost Detector": "WIFI_PAGE2_FEATURES = 3" in sketch,
    "third Wi-Fi page exposes Ghost Detector": '"Ghost Detector"' in sketch,
    "icon array matches the added entry": "wifi_page2_icons[WIFI_PAGE2_FEATURES]" in sketch and "bitmap_icon_eye2" in sketch,
    "both hardware and touch menu paths launch the feature": sketch.count("runSimple(WifiExtra::ghostSetup, WifiExtra::ghostLoop, WifiExtra::ghostExit, false)") == 2,
    "feature lifecycle is declared": all(name in header for name in ("ghostSetup", "ghostLoop", "ghostExit")),
    "feature lifecycle is implemented": all(f"void {name}()" in module for name in ("ghostSetup", "ghostLoop", "ghostExit")),
    "passive management frames are parsed": "wifi_ghost::parse" in module and "WIFI_PKT_MGMT" in module,
    "Wi-Fi scanner pause is released on exit": "WifiScan::resumeBackgroundWifiScan();" in module[module.index("void ghostExit()") :],
    "radio receive is stopped and callback detached on exit": "esp_wifi_set_promiscuous(false)" in module[module.index("void ghostExit()") :]
        and "esp_wifi_set_promiscuous_rx_cb(nullptr)" in module[module.index("void ghostExit()") :],
    "Patrol Scan is in More menu with matching icon array": 'other_NUM_SUBMENU_ITEMS = 5' in sketch and '"Patrol Scan"' in sketch and "other_submenu_icons[other_NUM_SUBMENU_ITEMS]" in sketch,
    "button and touch menu paths use standard feature lifecycle": sketch.count("runSimple(Patrol::setup, Patrol::loop, Patrol::exit, false)") == 2,
    "Patrol Wi-Fi scan is explicitly passive": "WiFi.scanNetworks(false, true, true, 120, 0)" in patrol,
    "Patrol BLE uses passive scan and current NimBLE value API": "setActiveScan(false)" in patrol and "BLEScanResults results = scanner->start(1, false);" in patrol,
    "Patrol reports aggregate observations without device identifiers": "WiFi.SSID(" not in patrol and "WiFi.BSSID(" not in patrol and "device.getName(" not in patrol,
    "Patrol activity score warms and tracks local baselines": "s_baselineSamples < 5" in patrol and "updateActivityScore();" in patrol,
    "Patrol exit is delegated to runSimple and resumes background scanning": "feature_exit_requested = true;" in patrol and "WifiScan::resumeBackgroundWifiScan();" in patrol[patrol.index("void exit()") :],
}

for label, passed in checks.items():
    print(f"{'PASS' if passed else 'FAIL'}: {label}")

if not all(checks.values()):
    raise SystemExit(1)
print(f"Ghost firmware wiring: {len(checks)} checks passed")
