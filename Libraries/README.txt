Bundled files for reference. READ THIS BEFORE USING THEM.

User_Setup v2.h  -> copy over libraries/TFT_eSPI/User_Setup.h for ESP32-DIV V2
User_Setup v1.h  -> same, for ESP32-DIV V1
User_Setup cyd.h -> same, for the CYD

TFT_eSPI must be configured by copying one of those files into the library.
The sketch cannot set its own display driver or SPI pins.

TFT_eSPI-master.zip ................. TFT_eSPI 2.5.43 (matches libraries.json)

SmartRC-CC1101-Driver-Lib-master.zip . CC1101 driver 2.5.7 -- REFERENCE ONLY,
  NOT FOR USE. This version declares a global `bool spi` at
  ELECHOUSE_CC1101_SRC_DRV.cpp:45 that collides with TFT_eSPI and produces the
  linker error in issue #253. Use 3.0.2 or newer from
  https://github.com/LSatan/SmartRC-CC1101-Driver-Lib instead. See docs/BUILD.md.

v1 Libraries/ ....................... Older copies for the V1 board. Same caveat
  on the CC1101 driver inside (2.5.7).

platform.txt ........................ A copy of the ESP32 core build file, kept
  for reference. Do not install it.
