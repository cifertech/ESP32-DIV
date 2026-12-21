# Patrol Scan

**Menu:** More → Patrol Scan.

Patrol Scan is a general-purpose, passive RF activity monitor. It reports aggregate counts and strongest received signal levels for nearby Wi-Fi access points and BLE advertisements. It does not display or store SSIDs, BSSIDs, BLE names, or BLE addresses. It does not associate with access points, send Wi-Fi probe requests, or connect to BLE devices; Wi-Fi scans are explicitly passive and BLE active scanning is disabled.

With correctly wired optional modules present, it also samples CC1101 RSSI at 315, 433.92, 868.35, and 915 MHz, and checks selected nRF24 channels for carrier activity. These coarse wideband sweeps alternate between scan cycles. They do not decode packets or identify transmitters.

The activity level uses a short warm-up baseline for Wi-Fi/BLE observation counts and nRF24 carrier counts, then scores activity above that local baseline alongside elevated CC1101 readings. It is a heuristic—not a probability, distance estimate, or indication of who operates a transmitter. The threshold, mute preference, and alert behavior are local UI controls; no GPS coordinates or scan records are saved by Patrol Scan. GPS Wardriver is a separate feature with separate logging controls.

Controls: Up/Down adjust the activity threshold, Select toggles mute, and Left exits. LED/buzzer behavior depends on the board's configured pins. The preview uses fabricated aggregate samples only and cannot access real radio hardware. Test radio reception and controls on the intended board; CI validates compilation and host-side logic, not reception quality.
