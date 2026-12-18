# Security

Report suspected vulnerabilities privately through GitHub's private vulnerability reporting if available. Do not post credentials in an issue. If a credential is exposed, revoke or rotate it immediately; deleting a file does not remove it from Git history, clones or backups.

## Current precautions

- Web OTA is disabled because the previous web login was client-side only and its upload endpoint accepted unauthenticated firmware. Use USB or a trusted SD card instead. SD updates are **not cryptographically authenticated** by this project; verify the image and control physical access.
- WiGLE upload is disabled because the previous implementation did not validate the TLS server certificate and could expose the API token. Export the CSV and upload it from a trusted computer instead.
- WiGLE configuration remains **plaintext on the SD card**, and credentials may be visible to anyone with access to that card. Token and Wi-Fi password fields are masked on screen, but masking is not encryption. Remove the config file from the card when no longer needed.
- Never commit `.env`, private keys, WiGLE configuration, or passwords. Use environment variables or an appropriate secret manager on a trusted machine; never embed a secret in browser-delivered code. `.gitignore` is only a preventive aid, not a way to remove already tracked data.
- Captive portal tools can store collected credentials in plaintext. Use test credentials only and protect or erase the device data after testing.

## Remaining work

Authenticated TLS requires a maintained trust anchor and a reliable clock; signed updates require trusted keys, device-specific deployment and recovery planning. Secure boot and flash encryption are hardware provisioning decisions that can permanently affect recovery; they have not been enabled here. Test all security changes on a V2 device before relying on them. A source scan cannot guarantee that all secrets or vulnerabilities are found.

The supported build currently pins Arduino ESP32 core 2.0.17, based on
[ESP-IDF 4.4.7](https://github.com/espressif/arduino-esp32/releases/tag/2.0.17).
Espressif lists the [ESP-IDF 4.4 branch as end-of-life](https://www.espressif.com/en/support/documents/advisories).
Upgrading requires a tested Arduino 3.x port; this change does not upgrade the
core or claim that every upstream advisory applies to this board or firmware.
