#!/usr/bin/env python3
"""Guard the V2.1 GPS/PN532 shared GPIO and UART ownership handoff."""
from pathlib import Path

root = Path(__file__).resolve().parents[2]
gps = (root / "ESP32-DIV/gps.cpp").read_text()
rfid = (root / "ESP32-DIV/rfid.cpp").read_text()
shared = (root / "ESP32-DIV/shared.h").read_text()

checks = {
    "V2 GPS RX and PN532 SS use the shared GPIO5": "#define GPS_UART_RX 5" in shared and "#define PN532_SS   5" in shared,
    "GPS startup resets and configures the shared input pin": "gpio_reset_pin(static_cast<gpio_num_t>(GPS_UART_RX))" in gps and "pinMode(GPS_UART_RX, INPUT_PULLUP)" in gps,
    "GPS UART startup checks available heap before allocating": "heap_caps_get_largest_free_block(MALLOC_CAP_8BIT)" in gps and "freeHeap < 6000u" in gps,
    "GPS UART accesses are serialized": "xSemaphoreCreateRecursiveMutex()" in gps and "gpsUartTake(pdMS_TO_TICKS(20))" in gps,
    "all GPS session starts use the guarded UART helper": "gpsSerial.begin(" not in gps[gps.index("static TFT_eSprite gScanPanel") :],
    "NFC takes the shared bus and parks PN532 chip-select": "reclaimSharedSpiBus();" in rfid and "digitalWrite(PN532_SS, HIGH);" in rfid,
    "NFC returns the shared bus after releasing chip-select": "void rfidRestoreBus()" in rfid and "restoreSdAfterSharedSpi();" in rfid[rfid.index("static void rfidRestoreBus()") :],
    "PN532 polling retry count is bounded": "setPassiveActivationRetries(0xFF)" not in rfid and "setPassiveActivationRetries(0x00)" in rfid,
}

for label, passed in checks.items():
    print(f"{'PASS' if passed else 'FAIL'}: {label}")

if not all(checks.values()):
    raise SystemExit(1)
print(f"V2.1 GPS/NFC handoff: {len(checks)} checks passed")
