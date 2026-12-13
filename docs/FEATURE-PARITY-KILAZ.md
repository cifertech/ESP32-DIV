# Feature parity: what KILAZ lists, and what you actually have

This file answers one question honestly: of the 87 features in KILAZ's README,
which does this firmware have, which does it genuinely lack, and which of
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
| Genuinely present here (some under a different name) | 37 |
| **Genuinely absent** | **50** |
| Listed by KILAZ but not physically possible as described | 3 |

The 50 absent ones are not all worth building. The sections below say why for
each, because "you are missing 50 features" is a number, and a plan is not.

These counts are checked by `tools/check_feature_parity.py`, which reads the
firmware's own submenu arrays and the captured KILAZ list. The first draft of
this document said 38/44: the hand count was wrong by one and by six, which is
exactly why the numbers are generated now.

## Present here, named differently

KILAZ's list overlaps this firmware more than a name-by-name comparison
suggests. These are not gaps:

| KILAZ name | This firmware |
|---|---|
| Evil Twin Detect | `analyzeNetworks()` flags duplicate SSIDs with different BSSIDs, shown in **WiFi Scanner → Deauth Detector** output |
| Deauth Detector | **Deauth Detector** (full feature, counts per network) |
| Probe Sniffer | Passive probe capture inside **Packet Monitor**, which additionally writes PCAP |
| WiFi Geiger | **Fox Hunt** — same job, plus trend direction and history |
| Bruteforce | **De Bruijn / Brute** (better: de Bruijn sequence rather than na&iuml;ve iteration) |
| Brightness | **Settings → Brightness** |
| Channel Analyzer | AP-per-channel counts already drawn by **WiFi Scanner**; a dedicated bar graph is a display change, not a new capability |
| Ping Scanner | **ARP Scanner** (ARP is strictly better on a local network: no ICMP blocking, returns MACs) |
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
reports whether the pair needed for an offline crack is present. This runs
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

Still absent, and the remaining work: writing a capture out in a form
`hashcat`/`aircrack-ng` accepts — `.hccapx`/`.22000` from the collected frames,
and PMKID extraction from the RSN information element in beacons. The detection
above is what those need as input; without it there is nothing to export.

### 2. Drone / Remote ID detection — highest competition value

Not in this firmware at all. Remote ID is legally mandated broadcast telemetry
(drone position, operator position, ID) on 2.4 GHz/5 GHz Wi-Fi and BLE. It is
**passive receive only**, which makes it a strong defensive/educational
demonstration and a clean rules-compliant feature.

To build: parse the ASTM F3411 Remote ID beacon payloads from BLE extended
advertisements and Wi-Fi NAN/Beacon frames. This is a well-specified public
format. Note the 5 GHz problem: the ESP32-S3 has **no 5 GHz radio**, so only
the 2.4 GHz and BLE bearers can be received. Say so on screen rather than
implying full coverage.

### 3. TPMS / weather / smart-meter decoders

KILAZ lists these under SubGHz. They are legitimate, well-documented receive-only
decoders and they fit this hardware (CC1101 at 315/433/915 MHz). Strong
educational and defensive value: decoding a tyre-pressure sensor or a weather
station is a concrete demonstration of sub-GHz protocol structure.

To build: one shared demodulator plus per-protocol field layouts. Realistically
each decoder is a small, self-contained parser, so this is a good "many small
wins" area rather than one large feature.

### 4. IR extras — cheapest wins on the list

**TV-B-Gone**, **HVAC controller**, and **Flipper `.ir` import**. This firmware
has `IR Record`, `Saved Profile`, and a `Universal Controller`; the missing
pieces are code tables and a file parser. `IRremoteESP8266` is already a
dependency and already ships the code sets.

Effort: low. No hardware change. `IR Brute Force`, `Macro Sequencer`, and a
protocol analyser are all variations on the same transmit path.

### 5. Flipper `.sub` / `.ir` import

Listed twice by KILAZ as "Flipper Import" / "Flipper File". This firmware reads
its own `/subghz/profiles_*.bin` and does **not** read Flipper formats. Both are
public, documented text formats. Adding a reader means captures from the wider
ecosystem work here, which is more valuable than any single decoder.

## Absent, but lower value or partly redundant

| Feature | Assessment |
|---|---|
| Station Tracker | Partly covered: ARP Scanner lists hosts and MACs. A persistent per-station association history is new, and useful, but narrow. |
| Rogue AP Scanner | Needs a user-maintained whitelist to be meaningful; a scan plus a stored list is a small addition. |
| Pwnagotchi Detect | A beacon-fingerprint matcher. Novelty; low competition value. |
| Camera Finder / WiFi Cam Detect | Pattern lists. The BLE side matches advertised names, so it reports what a device calls itself. Note this is a caution about the *method*, not a claim that nothing detects cameras: Wi-Fi cameras do emit traffic with recognisable characteristics, which is why KILAZ lists a separate traffic-pattern tool. |
| Flock Detect | Pattern list from `colonelpanichacks/flock-you`. Contested accuracy. Presented by KILAZ as detection, but it matches advertisement signatures. |
| BLE Fuzzer | Transmitting malformed BLE to unknown devices is a good way to break someone else's hardware. Low educational return. |
| GATT Explorer | Useful for BLE work, moderate effort, no competition urgency. |
| Android Spam / Flipper Spam | These exist to annoy people in crowds. Several competition rule sets treat deliberate disruption as disqualifying. |
| Beacon Cloner | Rebroadcasts captured iBeacons. Fits the "replay" model already here, low value. |
| Freq Analyzer / Freq Scanner / Multi-Freq Scanner / FZ Analyzer | Four entries for roughly one feature: sweeping the CC1101 across bands. The existing SubGHz jammer already steps frequencies. This is naming, not capability. |
| RAW Recorder | Overlaps `Replay Attack`. |
| ProtoView / Protocol Analyzer | Timing analysis; meaningful for protocol work, moderate effort. |
| Rolling Flaws | Testing rolling-code weaknesses in *your own* fobs is legal; doing it to a stranger's car is not. Build only against your own hardware, and expect scrutiny. |
| Tesla Charge Port, Car Key Analyzer, Genie Recorder, Garage Protocols, Doorbell Trigger/Brute, Security Sensors | Vehicle and building-access signals. See the legality section. |
| Button Checker, Device Info, LED Control, Screen Timeout, WiFi Setup, SubGHz Region, License | Settings/diagnostics. Real but trivial; **Device Info** and **SubGHz Region** are worth adding eventually because regulatory limits differ by region. |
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
