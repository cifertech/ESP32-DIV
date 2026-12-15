# ESP32WifiPhisher attribution

`ESP32-DIV/TcpConnectScan.h` adapts the nonblocking TCP connect scan in
[`src/networking/scanner.c`](https://github.com/Alexxdal/ESP32WifiPhisher/blob/c0b5aa673075440e4e7eb40ae1e4252de54842b4/src/networking/scanner.c)
at commit `c0b5aa673075440e4e7eb40ae1e4252de54842b4`, copyright
Alessandro D'Alterio, MIT licensed (see LICENSE). Error handling was tightened;
this is not the upstream SYN scanner or the rest of its ESP-IDF application.

The Google Fast Pair model ID examples used by the BLE spoofer are adapted
from [`src/ble/ble_spam.c`](https://github.com/Alexxdal/ESP32WifiPhisher/blob/c0b5aa673075440e4e7eb40ae1e4252de54842b4/src/ble/ble_spam.c)
at the same commit and license. Phone behavior and vendor IDs are not verified.
