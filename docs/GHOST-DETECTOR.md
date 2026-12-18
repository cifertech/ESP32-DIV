# Ghost Detector

The firmware entry is on **WiFi → next page → Ghost Detector**. It is a passive 2.4 GHz management-frame monitor.

## Device controls

- **Select:** pause or resume reception.
- **Right:** hop to the next channel immediately. While running, the monitor also hops channels 1–11 automatically.
- **Left:** exit. The promiscuous callback is detached and the background Wi-Fi scanner resumes.

The screen reports aggregate beacon, hidden-SSID beacon, probe-response, and probe-request **frame counts** plus the most recently observed RSSI/channel. These are frames, not counts of unique access points. Probe requests are from client devices; they are not evidence of a hidden access point. A hidden-SSID beacon count is only an observation, not proof of a malicious or rogue network.

The parser does not retain MAC addresses or SSID bytes, store packet contents, decrypt traffic, or transmit probe requests. The preview uses fabricated data and does not access hardware. Firmware builds are checked in CI, but actual reception and controls should still be verified on the target board and in the user's lab environment.
