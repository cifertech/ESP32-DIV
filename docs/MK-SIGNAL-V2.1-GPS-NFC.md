# MK Signal V2.1 GPS/NFC handoff notes

The MK Signal V2.1 firmware reference identifies GPIO5 as shared between GPS UART RX and PN532 chip-select. This repository adapts the relevant handoff fixes from [K-Spade/ESP32-DIV](https://github.com/K-Spade/ESP32-DIV), MIT-licensed, source revision `725701c916555f63a41e838736cb9d62d7e6f420`:

- GPS UART access is serialized. GPS startup checks heap headroom, resets the RX pin mux, configures it as input, and then starts UART. This lets GPS retake GPIO5 after NFC use without trying to initialize the UART driver when memory is critically fragmented.
- NFC pauses the GPS background task, reclaims the shared SPI bus, parks PN532 chip-select high before bus handoff, and sets PN532 passive activation retries to zero so each poll is bounded.

The reference project contains additional V2.1-specific NFC recovery logic and a forced tag-before-exit guard. Those parts are intentionally not copied: the forced guard can prevent normal exit without a readable tag, and its hardware assumptions have not been independently validated here. Existing NFC read/write feature behavior is otherwise unchanged.

Host tests check the pin handoff wiring and lifecycle calls. They do not replace testing on an MK Signal V2.1 board with a real GPS fix, PN532 detection, and SD access after leaving NFC.
