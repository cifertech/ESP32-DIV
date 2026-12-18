# TST-507 TPMS receive decoder reference

Source: https://github.com/cterwilliger/tst_tpms  
Upstream file: `examples/CC1101_tpms_recv_example.ino`  
Upstream license: MIT (copyright Chris Terwilliger, 2022).

This folder contains a small, hardware-independent decoder port derived from the upstream TST-507 example. The Manchester-I frame reconstruction, checksum rule, and field conversions are based on that example. The original RadioLib receive sketch is not copied into the production firmware.

## What it decodes

- TST-507 style 433.92 MHz OOK packets
- Manchester-I encoded 16-byte receive frames
- 24-bit sensor identifier
- checksum validation
- pressure and temperature fields

The helper intentionally does not contain the upstream example's hard-coded sensor-ID allowlist. It parses the ID carried by the received frame instead.

## Integration status

**Imported as a tested pure-logic helper; not yet connected to the live CC1101 receive path.** The existing firmware uses ELECHOUSE_CC1101, while the upstream example uses RadioLib and a different packet-engine configuration. The receive configuration, sync handling, timing and actual sensor compatibility must be validated before this can be advertised as a working on-device tool.

No transmission, replay, or sensor modification is implemented. This is receive-only parsing.

See `TST507Decoder.h` and `tests/tst507_decoder_test.cpp`.
