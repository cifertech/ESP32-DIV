<sub># SomloK tool audit and safe upstream ports

This audit compares SomloK's 93-name catalog with the current ESP32-DIV firmware and tracks public source candidates. A menu-name match is not proof of working parity; radio behavior still needs physical validation.

## Already present or substantially overlapping

- Wi-Fi scanning, packet monitoring, deauthentication detection, channel-count display, rogue-AP heuristics, ARP discovery and Fox Hunt.
- BLE scanning, passive device detection, beacon cloning and related BLE utilities.
- NRF24 scanning/analysis and existing 2.4 GHz tools.
- IR recording, saved profiles, limited Flipper raw IR import, macros, universal remote and candidate TV power codes.
- SubGHz frequency scanning, saved profiles, replay-related code, and generic experimental receive-only decoder screens.
- System information, settings, SD-backed storage and device utilities.

See `docs/FEATURE-PARITY-KILAZ.md` for the detailed caveats and current implementation notes.

## Safe gaps worth sourcing

| Capability | Current assessment | Public source candidate | Status |
|---|---|---|---|
| TST-507 TPMS receive decoder | Generic placeholder only; no validated protocol parser | [cterwilliger/tst_tpms](https://github.com/cterwilliger/tst_tpms) — MIT, includes a CC1101/RadioLib receive example | Decoder helper imported under `ESP32-DIV/TST507Decoder.h`; radio integration pending |
| Broader TPMS protocol coverage | Not established | [alatekka/TPMS-RTL433](https://github.com/alatekka/TPMS-RTL433) — GPL-3.0, ESP32-S3 + CC1101, 25 protocol claims | Research only; GPL obligations and code/hardware review required before any port |
| Weather-station decoding | Generic placeholder only | [BresserWeatherSensorReceiver](https://github.com/matthias-bs/BresserWeatherSensorReceiver) — MIT, supports CC1101/ESP32; [OpenMQTTGateway](https://github.com/1technophile/OpenMQTTGateway) / [rtl_433](https://github.com/merbanan/rtl_433) | Bresser is the best permissive candidate found, but its current library depends on RadioLib 8.0.0; the project currently pins Arduino ESP32 2.0.17 and does not include RadioLib. Import only after dependency/API compatibility review |
| Smart-meter decoding | Generic placeholder only | [rtl_433](https://github.com/merbanan/rtl_433) and protocol-specific repositories | Research candidate; regional protocol/hardware compatibility not established |
| Remote ID receive decoding | Already present as a host-tested Open Drone ID parser path; on-device/hardware scope remains limited | [opendroneid/opendroneid-core-c](https://github.com/opendroneid/opendroneid-core-c) — Apache-2.0 | Existing project implementation; no duplicate import planned |
| Flipper SubGHz file import | Not implemented | Flipper </sub>