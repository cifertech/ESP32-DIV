# Wireless competitions, radio capability and legal limits

This note is for anyone planning to use this project (or a device it runs
on) in a competition, demo, CTF or classroom setting. It is **not legal
advice**. Radio law depends on your jurisdiction and is enforced; check with
the organiser and the local regulator before transmitting anything.

## 1. What the hardware can actually do

The default target is an ESP32‑S3:

| Capability | Supported by the S3? | Notes |
| --- | --- | --- |
| 2.4 GHz Wi‑Fi (802.11 b/g/n) | yes | monitor/promiscuous mode available in ESP-IDF |
| Bluetooth LE | yes | advertisements, scanning, some injection |
| Bluetooth Classic | **no** | needs a different SoC |
| 5 GHz Wi‑Fi | **no** | no 5 GHz radio |
| 6 GHz Wi‑Fi (Wi‑Fi 6E) | **no** | no 6 GHz radio |
| Sub‑GHz (315/433/868/915 MHz) | only with an external module | e.g. CC1101-style board |
| RFID/NFC (13.56 MHz) | only with an external module | e.g. MFRC522 |
| IR | only with an external LED/receiver | |
| GPS | only with an external module | |

A menu item in the firmware means the *code path exists*, not that the
required radio is on your board. Do not claim a capability in a competition
submission unless you have demonstrated it on your hardware.

## 2. What the tools in this repo do

| Tool | Transmits? | Notes |
| --- | --- | --- |
| `tools/SpectraSurvey` | **no** | idle until started; passive scans only |
| `tools/inspect_wifi_pcap.py` | no | offline file parsing |
| `tools/check_touch_settings.py` | no | offline file validation |
| `web/device/` preview | no | browser rendering only |
| `integrations/llm-redteam/` | no (dry run) | host-side; contacts no radio |
| Main firmware features | **some do** | deauth, beacon spam, jamming, replay, etc. |

The main firmware contains offensive features. They are upstream
functionality, not additions from this branch. If you use them, you are the
transmitter and you are responsible for authorisation.

## 3. Legal boundaries (typical, not universal)

Most jurisdictions regulate radio transmission by frequency, power and
purpose. In broad terms:

- **Jamming** (deliberately interfering with a radio service) is illegal in
  most countries, including for Wi‑Fi and Bluetooth. Owning a jammer is
  itself illegal in some places.
- **Deauthentication / disassociation floods** interfere with networks you
  do not own. This is usually treated as interference or unauthorised
  access, even if no data is read.
- **Beacon spam / SSID spoofing / evil-twin style attacks** can constitute
  deception or unauthorised network operation.
- **Passive reception** is generally less regulated than transmission, but
  intercepting communications you are not a party to may still be unlawful.
- **Capture of credentials** ("captive portal") is a phishing technique.
  Using it against real users is fraud/unauthorised access in most places.

**Permission or shielding does not create a legal exception for jamming.**
A Faraday cage limits emissions but does not make deliberate interference
legal, and competition rules usually prohibit it regardless.

## 4. Competition / demo checklist

Before a demo or competition entry:

- [ ] Get written authorisation from the organiser for any transmission,
      and know the allowed bands, channels and power.
- [ ] Prefer a shielded or conducted setup (cabled attenuator/dummy load)
      where the rules allow it, so nothing radiates beyond your bench.
- [ ] Do not transmit on bands you do not have a licence for.
- [ ] Do not target other teams' devices, networks or people.
- [ ] Label simulated/dry-run results as simulated — never present them as
      measured interference or measured model behaviour.
- [ ] Keep logs anonymised; do not publish captured SSIDs, MACs or
      credentials.
- [ ] Have a stop plan: a way to power down transmitters immediately.

## 5. Responsible presentation

If you publish results from this project:

- Separate **host-test results** (helper logic, parsers, simulated models)
  from **hardware results** (measured on a device).
- State which board, firmware commit and toolchain produced a result.
- Do not describe the browser preview as an emulator or as device footage.
- Do not claim a vulnerability in a real product based on a menu label.

## 6. If you are unsure

Ask the organiser and, if needed, the local regulator. When in doubt, run
the offline tools (survey, pcap inspector, dry-run pipeline, preview) — they
transmit nothing and are useful for demonstrating the analysis side of a
project without legal risk.
