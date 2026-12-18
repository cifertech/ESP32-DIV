#!/usr/bin/env python3
"""Guard the Ghost Detector menu-to-radio lifecycle wiring."""
from pathlib import Path

root = Path(__file__).resolve().parents[2]
sketch = (root / "ESP32-DIV/ESP32-DIV.ino").read_text()
module = (root / "ESP32-DIV/WifiExtra.cpp").read_text()
header = (root / "ESP32-DIV/WifiExtra.h").read_text()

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
}

for label, passed in checks.items():
    print(f"{'PASS' if passed else 'FAIL'}: {label}")

if not all(checks.values()):
    raise SystemExit(1)
print(f"Ghost firmware wiring: {len(checks)} checks passed")
