# Feature parity: what KILAZ lists, and what you actually have

This file answers one question honestly: of the 87 features in KILAZ's README,
which names overlap this firmware, what needs further verification, and which of
KILAZ's claims should not be trusted as a shopping list.

It exists because "make sure I have everything they have" is a request that
deserves a real audit, not a checkbox. Three of the findings below are
uncomfortable: some KILAZ features are things this firmware already does better,
several are physically impossible as described, and at least two are of
questionable legality in a competition setting.

## The count

| | Count |
|---|---|
| Features KILAZ lists | 87 |
| Menu-name matches (including approximate mappings) | 68 |
| **No menu-name match** | **19** |
| Listed by KILAZ but not physically possible as described | 3 |

These are **name-based screening counts, not verified feature parity**. A match
can be partial or misleading: for example, an RF scanner is not necessarily a
waterfall analyzer, and ARP discovery is not an ICMP ping sweep. Likewise, a
missing menu name does not prove a capability is absent. Many entries imported
into the Wi-Fi page 3, Bluetooth page 3, 2.4 GHz page 2, SubGHz pages 2–3, and
IR HVAC menus are placeholder tables, generic CC1101 FIFO decoders, or spoofable
BLE name-match heuristics that have not been validated on physical hardware.
Each feature must be checked against its description and tested on hardware
before claiming parity.

These counts are checked by `tools/check_feature_parity.py`, which reads the
firmware's own submenu arrays and the captured KILAZ list. The first draft of
this document said 38/44: the hand count was wrong by one and by six, which is
exactly why the numbers are generated now.

## Present here, named differently

KILAZ's list overlaps this firmware more than a name-by-name comparison
suggests. These are not gaps:

| KILAZ name | This firmware |
|---|---|
| Evil Twin Detect | Dedicated WiFi page 2 screen scans and cycles through APs sharing an SSID with different BSSIDs. **Verify** runs a targeted active scan for the selected SSID on its channel and reports the number of distinct responding BSSIDs (bounded to 32 records). The initial comparison includes at most 64 APs and skips hidden names. This remains a heuristic: legitimate mesh networks can match, scan results can be incomplete, and BSSIDs can be spoofed. It does not deauthenticate or disrupt clients. |
| Deauth Detector | **Deauth Detector** (full feature, counts per network) |
| Probe Sniffer | Passive probe capture inside **Packet Monitor**, which additionally writes PCAP |
| WiFi Geiger | **Fox Hunt** — same job, plus trend direction and history |
| Bruteforce | **De Bruijn / Brute** (better: de Bruijn sequence rather than na&iuml;ve iteration) |
| Brightness | **Settings → Brightness** |
| Channel Analyzer | Dedicated WiFi page 2 screen displays channel 1–14 AP counts as scaled bars from a Wi-Fi scan. Counts are not channel utilization or interference measurements; available channels depend on the radio configuration. |
| Ping Scanner | **ARP Scanner** (local ARP discovery, not an ICMP ping sweep) |
| Skimmer Detect | **Bluetooth → Skimmer Detect** |
| MouseJack Detect | **2.4GHz → MouseJack Scan** |
| Proto Kill | **2.4GHz → Proto Kill** |

## Absent, and genuinely worth building for a competition

These are real capabilities this firmware does not have. Ordered by value.

### 1. EAPOL / PMKID capture — highest value — **detection landed, export pending**

KILAZ lists both as separate features. This was the single biggest genuine gap:
**Packet Monitor writes PCAP but did not capture or identify WPA handshakes.**
For a wireless CTF that is usually the difference between a useful capture and
a file of beacons.

**Status: handshake detection is now implemented** (`ESP32-DIV/Eapol.h`,
`ESP32-DIV/Eapol.cpp`, wired into the promiscuous callback in `wifi.cpp`).
It classifies EAPOL-Key frames as M1-M4 per BSSID in a fixed-size table, and
reports observed message types. These are aggregated by BSSID, not by client
or replay counter, so they do not prove that a valid matching pair was captured. This runs
whether or not PCAP logging is on, so it works without an SD card.

Two details that decide whether this works at all, both of which bit during
implementation and are covered by tests:

- QoS data frames put the payload 2 bytes later than ordinary data frames.
  APs commonly send handshake frames as QoS data, so a parser that only knows
  the 24-byte header silently finds nothing on many networks.
- The Key Information bit layout is widely misquoted. `0x0008` is Key *Type*
  (pairwise), not Key Ack; Ack is `0x0080` and MIC is `0x0100`. Since every
  handshake message has the pairwise bit set, treating `0x0008` as Ack
  classifies all four messages as M1 — a failure that looks like "no
  handshakes" rather than a parser bug. M2 and M4 also share their
  Ack/MIC/Install flags and differ only in the Secure bit (`0x0200`).

Packet Monitor can write raw PCAP to SD when available, including data frames;
external tools may be able to process a sufficiently complete capture. Direct
`.hccapx`/`.22000` export is not implemented. Packet Monitor now also extracts
PMKID KDEs from complete plaintext M1 frames, recording up to eight unique
AP/station/value tuples and reporting them over Serial on exit. PMKID data is
also present in any successfully saved raw PCAP; no separate PMKID file is
created. RSN-element PMKIDs and active solicitation are not supported. Capture
completeness and compatibility have not been validated on hardware.

### 2. Drone / Remote ID detection — partial Wi-Fi beacon support

Packet Monitor now passively recognizes ASD-STAN/ASTM Remote ID message-pack
beacons on its current 2.4 GHz channel. At capture teardown it decodes the most
recent pack using the Apache-2.0 Open Drone ID core and reports it over Serial.
This is not an on-screen detector, and it neither scans all channels
simultaneously nor supports BLE, Wi-Fi NAN, 5 GHz, or proprietary drone
protocols. Beacons and reported positions are unauthenticated and can be spoofed.
The ESP32 has no 5 GHz radio. Hardware validation remains outstanding.

### 3. TPMS / weather / smart-meter decoders

KILAZ lists these under SubGHz. They are legitimate, well-documented receive-only
decoders and they fit this hardware (CC1101 at 315/433/915 MHz). Strong
educational and defensive value: decoding a tyre-pressure sensor or a weather
station is a concrete demonstration of sub-GHz protocol structure.

To build: one shared demodulator plus per-protocol field layouts. Realistically
each decoder is a small, self-contained parser, so this is a good "many small
wins" area rather than one large feature.

### 4. IR Remote — partially implemented

The recorder already displays decoded protocol, bit count and waveform. It now
also logs mark/space timing ranges for each new capture. The carrier shown is
the **transmit setting**, not a measured receive frequency.

**Flipper Raw Import** reads `/ir/import.ir` and converts supported raw buttons
into new, non-overwriting `/ir/ir_import_NNNN.bin` saved profiles. Use Saved
Profile to replay them. The importer skips parsed-protocol buttons, raw signals
with more than 512 timings or timing values above 65535 microseconds, and
non-integer-kHz carrier frequencies outside 20–100 kHz. Duty cycle is not
preserved. It reports imported, skipped and error counts. It is not a complete
Flipper `.ir` implementation; target hardware and timing fidelity still require
validation.

**TV-B-Gone** now cycles 54 NEC, Samsung, and Sony candidate codes adapted
from the MIT-licensed SkidBGone repository. They are not verified to work as
power commands on every model, and this is not the hundreds-of-brands library
claimed by KILAZ. **IR Brute Force** sweeps 256 NEC commands for a selected
8-bit address, using the IRremoteESP8266 encoder; other protocols and extended
addresses are not covered. Both require an explicit start and can be stopped.
A preloaded HVAC controller remains unimplemented. **Macro Sequencer** reads `/ir/macro.txt`, preflights up to
16 saved captures, and runs them with per-step delays. It cannot edit macros
on-device; Left cancels between transmissions, not during a blocking IR frame. The existing universal remote is
profile-driven; it does not imply those libraries are present.

### 5. Flipper `.sub` import

The firmware reads its own `/subghz/profiles_*.bin`; Flipper `.sub` files are
not implemented. The limited raw-only `.ir` conversion above does not change
SubGHz support.

## Absent, but lower value or partly redundant

| Feature | Assessment |
|---|---|
| Station Tracker | Packet Monitor now records bounded association request/response observations per station and AP, reporting them on Serial at teardown. It is channel-dependent, tracks only twelve pairs, does not persist across sessions, and cannot prove a client remains associated. |
| Rogue AP Scanner | **WiFi page 2 → Rogue AP Scanner** runs a bounded active scan, lets the user trust/untrust selected BSSIDs, and stores up to 24 trusted BSSIDs in NVS. “Not trusted” means only “not in your local list”—not proof of a rogue AP. The list is manually curated, BSSIDs can be spoofed, and only the first 24 scan results are retained for display. |
| Pwnagotchi Detect | A beacon-fingerprint matcher. Novelty; low competition value. |
| Camera Finder / WiFi Cam Detect | Pattern lists. The BLE side matches advertised names, so it reports what a device calls itself. Note this is a caution about the *method*, not a claim that nothing detects cameras: Wi-Fi cameras do emit traffic with recognisable characteristics, which is why KILAZ lists a separate traffic-pattern tool. |
| Flock Detect | Pattern list from `colonelpanichacks/flock-you`. Contested accuracy. Presented by KILAZ as detection, but it matches advertisement signatures. |
| BLE Fuzzer | Transmitting malformed BLE to unknown devices is a good way to break someone else's hardware. Low educational return. |
| GATT Explorer | Useful for BLE work, moderate effort, no competition urgency. |
| Android Spam / Flipper Spam | The existing BLE Spoofer includes Google Fast Pair and a Samsung-format placeholder; Google model IDs now vary, but popups and Samsung compatibility are unverified. Flipper Spam broadcasts one selected 16-bit service signature as nonconnectable BLE advertising; it does not emulate a Flipper or GATT. Hardware testing remains necessary. |
| Flipper Detect | Passive four-second scan for 16-bit advertised service UUIDs 0x3081–0x3083, reporting match count and strongest RSSI. It does not parse the 32/128-bit signatures supported by Ghost ESP. Signatures are spoofable and do not authenticate a device. |
| Beacon Cloner | Implemented under Bluetooth page 2: scans for standard iBeacon manufacturer data, lets the operator select a result, and rebroadcasts its UUID, major, minor and TX-power field. It does not clone the source MAC or arbitrary BLE services. Hardware testing remains necessary. |
| Freq Analyzer / Freq Scanner / Multi-Freq Scanner / FZ Analyzer | Four entries for roughly one feature: sweeping the CC1101 across bands. The existing SubGHz jammer already steps frequencies. This is naming, not capability. |
| RAW Recorder | Overlaps `Replay Attack`. |
| ProtoView | SubGHz timing analysis remains a gap; IR Record includes a waveform and basic timing statistics. |
| Rolling Flaws | Testing rolling-code weaknesses in *your own* fobs is legal; doing it to a stranger's car is not. Build only against your own hardware, and expect scrutiny. |
| Tesla Charge Port, Car Key Analyzer, Genie Recorder, Garage Protocols, Doorbell Trigger/Brute, Security Sensors | Vehicle and building-access signals. See the legality section. |
| Screen Timeout, SubGHz Region, License | Settings/diagnostic gaps. Regional limits differ, so a SubGHz region selector needs a validated frequency policy, not merely a label. |

**Device Info** is now available under Tools. It shows firmware, board and chip
identification, CPU frequency, free heap, chip temperature and battery voltage
when available. Fuel-gauge-derived voltage is explicitly marked as an estimate.
**Button Checker** now shows physical PCF8574 navigation buttons separately
from the touch-navigation controls. Hold Select for two seconds to exit. It
reports when the PCF is not detected, but cannot diagnose electrical faults
that present as an apparently valid input.

**WiFi Setup** accepts a manually entered SSID and password and connects for the
current session; it supports open networks. Credentials are not saved to flash
by this feature, and the keyboard masks the password while typing.
Other radio tools may disconnect or replace the connection. It does not provide
saved profiles or a network scan in this screen.

Physical hardware behavior remains to be validated.
| Multi-Channel 24 | Uses three NRF24 modules at once. Fleetingly useful; the hardware cost is a board change. |

## Three KILAZ claims that cannot work as described

This matters for a competition: if you budget effort against this list, three of
its entries will consume time and never function.

1. **PMKID + EAPOL "capture" while also listing Karma.** All are listed as
   separate tools. Monitor-mode capture and AP emulation both require exclusive
   control of the radio. They are sequential operations, not concurrent
   features, and the README presents them as a menu of capabilities.

2. **"Detects 50+ camera BLE patterns including Hikvision"** and similar
   detection claims. Hikvision cameras are not BLE devices. These lists are
   string matches against advertisement names, so the feature reports what a
   device *calls itself*, not what it is. A renamed beacon defeats it entirely,
   and a false-positive is indistinguishable from a detection. Treat any
   pattern-list detector as a hint, never as evidence.

3. **Driver / fleet detection via "characteristic beacon frame patterns."**
   The same problem, with higher stakes: if you present it to judges as
   detecting a drone or a tracker, and it is matching a name string, the claim
   will not survive a question. Remote ID (§2 above) exists precisely because
   name-matching does not work.

There is also a structural red flag: 87 features over 4.8 release versions with
no published source, no tests, and no licence. Features that cannot be inspected
cannot be trusted to work, and the ones listed above demonstrably cannot.

## Legality, specifically for a Washington State competition

This is not legal advice and you should confirm with the organiser. But the
shape of it:

- **Transmitting** (jamming, deauth, spoofing, replaying captured key fobs) is
  regulated by the FCC. Jamming is illegal outright, with no educational
  exemption; a competition does not create one.
- **Receiving** (Remote ID, TPMS, weather, smart meters, EAPOL capture on your
  own test network) is generally lawful and is where the defensive and
  educational value actually lives.
- A likely reason to be wary of KILAZ's automotive and doorbell content: a
  recording of a specific vehicle's unlock code is a credential for that
  vehicle. Possessing and transmitting it against a vehicle you do not own is
  the activity enforcement pursues, regardless of stated intent.

For a "pen testing, defense, offense" contest the defensible, high-scoring work
is all receive-side and own-facility: handshake capture on your own AP, Remote
ID, protocol decoding, rogue-AP and deauth detection, and re-identification of
trackers. That is also what the items in "genuinely worth building" above are.

## Recommended order

1. ~~**EAPOL / PMKID capture**~~ — *detection done*. Handshake classification
   landed; hashcat-compatible export is the follow-up.
2. **Remote ID** — clean, legal, currently absent, high demonstration value.
3. **IR code tables + `.ir` import** — cheapest wins; libraries already present.
4. **`.sub` import** — ecosystem interop, small parser.
5. **TPMS + weather decoders** — one at a time, each self-contained.

Everything else on KILAZ's list is either already here under another name,
redundant naming, implausible as specified, or a settings toggle.

## What this document will not do

It will not copy KILAZ's firmware. That remains impossible for the reasons in
`KILAZ-REVIEW.md`: no source, no licence. Everything above is either already
implemented here or a specification for writing it correctly, and each item
names the public format or library it would be built on.
