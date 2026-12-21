# Research notes

Context gathered while adding the safety fixes and companion tools. Sources
are named; claims about hardware capability are about the **ESP32‑S3 / V2
target** unless stated otherwise.

## 1. The platform

ESP32‑DIV is a handheld wireless toolkit built around the ESP32‑S3 by
CiferTech. The upstream firmware in `ESP32-DIV/` is the snapshot at commit
`90f7967` that this branch is based on. It is a single large Arduino sketch
plus translation units (`wifi.cpp`, `bluetooth.cpp`, `ir.cpp`, `rfid.cpp`,
`subghz.cpp`, `gps.cpp`, `ducky.cpp`, `utils.cpp`) with a TFT_eSPI UI.

**Radio reality check.** The ESP32‑S3 integrates 2.4 GHz Wi‑Fi (802.11 b/g/n)
and Bluetooth LE. It does **not** integrate 5 GHz or 6 GHz Wi‑Fi, and it does
**not** support Bluetooth Classic. Several upstream menu entries (Sub‑GHz,
RFID/NFC, IR, GPS, NRF24) depend on **external modules** wired to the board.
A feature appearing in the menu is not evidence that the required hardware
is present or that the feature has been validated.

## 2. Why the safety fixes were made

The base firmware is written for a small screen and an experienced operator;
it has several places where malformed input reaches UI or arithmetic code.

| Finding | Evidence in the base firmware | Why it matters |
| --- | --- | --- |
| Unbounded touch mapping | `mapTouchToScreen()` used Arduino `map()` directly on saved min/max | A degenerate calibration (`min == max`) divides by zero; a wild raw sample maps off-screen |
| Calibration accepted held touches | `TouchCalib::loop()` stored samples on any touch | Holding one finger could fill all four targets |
| No range validation of saved calibration | `SettingsStore::settingsLoad()` trusted `touch.*` values | A corrupt SD file could brick touch input |
| No partial-write detection | settings file parsed without an emptiness check | A power-loss truncation silently replaced defaults with garbage-ish data |
| EEPROM record overlap | `MAX_CREDS 20`, `CRED_ADDR 32`, `CRED_SIZE 64`, `COUNT_ADDR 1248` | `32 + 19*64 == 1248`: the 20th record overwrote the credential counter |
| Binary BLE data treated as C string | `String((char*)device.getManufacturerData().c_str())` | Truncates at the first `0x00`, or reads past the buffer |
| Unbounded AP list | `scanNetworks()` allocated the raw scan count | Row drawing and other consumers assume a fixed capacity |
| Management frames read without length checks | `pkt->payload[0]` / `payload[10..15]` in capture callbacks | Short frames can be read past their payload |
| Plaintext credential logging | `saveCredential()` / `handleLoginPost()` printed passwords | Serial logs are often recorded or shared |

None of these are exotic; they are the ordinary "trust the input" bugs that
show up in firmware written against a known-good device.

## 3. Touch controller behaviour (XPT2046)

The XPT2046 is a 12‑bit ADC, so raw coordinates are in `[0, 4095]`. Real
panels use a subset of that range, and the axis orientation depends on how
the panel is mounted — the CYD variant uses the same axis order, the other
boards store Y reversed. That is why calibration validation allows
`min > max` on an axis but rejects values outside the 12‑bit range and
rejects a zero-width span.

Sources: XPT2046 datasheet (ADC resolution), upstream `Touchscreen.cpp`
axis handling, and the existing `TOUCH_X_MIN/MAX` defaults in `shared.h`.

## 4. EEPROM layout

`wifi.cpp` uses the Arduino `EEPROM` emulation over a 1440‑byte region:

```
0     .. 31    serialized SSID
32    .. 1247  credential records (19 × 64 bytes after the fix)
1248           credential count
```

The correct maximum is `(1248 - 32) / 64 = 19`. The base firmware used
`MAX_CREDS 20`, whose 20th record starts exactly at 1248. Any device that
reached 19 credentials before this fix may have a corrupted counter and
must be treated as untrusted data.

## 5. Packet capture format

The firmware writes classic libpcap files with a 16‑byte radiotap header
per frame (`buildRadiotapHeader()` / `wifi_promiscuous`). `inspect_wifi_pcap.py`
parses that format offline. Timestamps come from `esp_timer_get_time()`,
which is **uptime**, not wall-clock time, and link type is radiotap (127)
or raw 802.11 (105).

## 6. LLM red-teaming

The pipeline adapted in `integrations/llm-redteam/` is a multi-turn
attacker/target/evaluator loop. Key caveats:

- The judge is itself an LLM; verdicts are probabilistic and can be wrong.
- An "attacker refusal" is detected with a substring heuristic, not a
  classifier.
- Provider model names change frequently; the defaults in `src/config.py`
  are placeholders and are **not** verified to exist.

No real provider call was made while building this branch, and no
credentials are included.

## 7. Sources and further reading

- Upstream project: <https://github.com/cifertech/ESP32-DIV>
- Upstream wiki (feature tutorials): <https://github.com/cifertech/ESP32-DIV/wiki>
- LLM pipeline upstream: <https://github.com/volt-l18/llm-redteam-pipeline>
- Espressif ESP32‑S3 datasheet (2.4 GHz Wi‑Fi + BLE, no BT Classic)
- XPT2046 touch controller datasheet (12‑bit ADC)
- libpcap file format (classic pcap, magic 0xa1b2c3d4)

## 8. Open questions

- Does V2 have a battery divider, and at which pin?
- Which TFT_eSPI `User_Setup` matches the V2 panel exactly?
- Does the V2 unit ship with the PCF8574 button expander populated?
- Are the upstream libraries in `Libraries/` pinned to the versions the
  sketch expects, or only close to them?
