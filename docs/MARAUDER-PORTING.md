# What can move over from ESP32Marauder

[ESP32Marauder](https://github.com/justcallmekoko/ESP32Marauder) is a much
larger and more mature project than SPECTRA/ESP32-DIV. This note records what
was actually evaluated, what was taken, and what was deliberately not — so the
answer is not "it is too different" hand-waving.

## Licence: MIT, so porting is possible

GitHub's licence detector reports `license: none` for Marauder, which is wrong
and worth stating loudly: the repository **does** contain a `LICENSE` file, and
it is MIT.

```
MIT License
Copyright (c) 2020 Just Call Me Koko
```

MIT permits use, modification, and redistribution provided the copyright notice
and permission notice are retained. Anything taken from Marauder into this
repository must carry that attribution. The detector missing the file is not a
licence problem, but it means the licence is easy to overlook — hence this note.

## Feature overlap is high, so most of it is redundant

Both projects do packet monitoring, beacon spamming, deauth, WiFi scanning, and
BLE work. Copying comparable features wholesale would mean replacing working,
tested code with untested code for no functional gain. Marauder's value here is
in **specific self-contained logic**, not in its feature list.

## What was portable, and what was taken

Marauder's genuinely dependency-free units were identified by checking their
include lists:

| File | Includes | Verdict |
|---|---|---|
| `PcapHeader.h` | `<stddef.h> <stdint.h>` | Portable. DIV already writes PCAP; see below |
| `WigleFormat.h` | `<stdint.h>` | Portable. Taken (the bounds convention) |
| `IPv4Range.h/.cpp` | `<cstdint>` | Portable, but DIV has no ARP-scan equivalent to use it |
| `MarauderMacAddress.h/.cpp` | `<stdint.h> <string.h>` | Portable, overlapping DIV's own MAC helpers |

### Taken: the WiGLE 5 GHz channel bound

The useful thing in `WigleFormat.h` is not the CSV header — DIV's header was
already byte-identical — but the **channel range convention**:

```cpp
constexpr uint16_t wigleFrequencyMHz(uint16_t channel) {
  return (channel >= 1 && channel <= 13)
    ? 2407 + (channel * 5)
    : (channel == 14)
      ? 2484
      : (channel >= 32 && channel <= 177)   // <- upper bound
        ? 5000 + (channel * 5)
        : 0;
}
```

DIV had no upper bound. That is a real defect, not a style difference:

- `ESP32-DIV/wifi.cpp` `pcapChannelToFreqMHz()` used `channel >= 32`, so a
  corrupt or hostile packet claiming channel 200 wrote **6000 MHz** into the
  PCAP file — a frequency that is not a Wi-Fi channel.
- `ESP32-DIV/gps.cpp` `wardWifiChannelToMHz()` had the same shape, and that
  value goes into the `Frequency` column of a WiGLE CSV that is **uploaded to a
  public database**. An invented frequency there pollutes shared data.

Both now cap at 177 (5885 MHz) and return 0 outside the band, matching WiGLE and
Marauder. `tools/check_channel_freq.py` enforces it, and is negative-tested.

No Marauder source was copied: the bound is a published band-plan fact, applied
to DIV's own functions. The convention is credited here.

## What was evaluated and not taken

| Marauder area | Why not |
|---|---|
| `EvilPortal`, `CensorText`, `Knowledge` assets | Large HTML assets and a different portal architecture; DIV has its own captive portal |
| `SDInterface`, `Buffer`, `CommandLine` | Marauder's own storage/serial abstraction; DIV has a different one, and swapping it touches every module |
| `AXP192`, `BatteryInterface` | DIV reports battery via IP5306 + ADC instead; adding AXP192 buys nothing without that hardware |
| M5Stick / Flipper / Xiao LED drivers | Board-specific to hardware DIV does not support |
| `WiFiScan`, `ReconMission`, `TargetList*` | Deeply coupled to Marauder's state machine and UI; re-implementing it would be a rewrite, not a port |
| `RemoteId*`, `CsiMotionMonitor` | Genuinely new capabilities, but each needs a UI, storage, and its own validation. Out of scope without hardware to test on |

The last row is worth being explicit about: those are the features where
Marauder offers something DIV does not. They are also the ones that cannot be
ported responsibly here, because none of it can be compiled or run in this
environment.

## If you want to port further

1. **Check the licence header first.** MIT requires keeping the copyright
   notice. Files derived from Marauder need it in the file, and a line in this
   document.
2. **Prefer the dependency-free units.** Anything that includes Marauder's own
   headers pulls in its state machine.
3. **Expect library drift.** Marauder tracks newer ESP32 cores than the 2.0.17
   this project pins. Code that compiles there may use APIs that do not exist
   in 2.0.17.
4. **Add a checker.** Every fix in this project is paired with a tool that
   fails when the fix is reverted; a ported unit should get the same treatment
   or it will silently drift.
