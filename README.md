# ESP32-DIV

ESP32-DIV is a handheld ESP32-based wireless toolkit with a touchscreen. The firmware includes Wi-Fi, Bluetooth, 2.4 GHz, Sub-GHz, IR, RFID and other tools; some functions require additional hardware.

![ESP32-DIV interface preview](docs/images/preview-frames.png)

## Get started

1. Back up your device's firmware and data before flashing. Check your board version and review the [V2 validation guide](docs/V2-VALIDATION.md).
2. Use the [browser flasher](https://deoviron3d.github.io/ESP32-DIV/) or follow the [build and flashing instructions](docs/BUILD.md). Select the correct V2, V1 or CYD image.
3. Test the display, controls and attached peripherals before relying on the device.

The browser flasher serves builds from `main`, not necessarily the code on this branch. See [Pages documentation](docs/PAGES.md) for details.

## Features

- **Wi-Fi:** scanning, packet monitoring and capture, network testing and Fox Hunt.
- **Bluetooth:** BLE scanning, advertisements, iBeacon cloning and HID tools.
- **2.4 GHz and Sub-GHz:** tools for compatible NRF24 and CC1101 modules.
- **IR:** recording and replay, limited Flipper raw import, macros, a TV code sweep and NEC command sweep. See [IR macros](docs/IR-MACROS.md).
- **Other:** RFID/NFC, GPS and device utilities where supported by the hardware.
- **TCP port scan:** connect with Tools → WiFi Setup, then use Tools → TCP Port Scan to scan 20 common ports on one IPv4 address. A timeout does not prove a port is closed.

Capabilities vary by board, peripherals and implementation. The [KILAZ feature comparison](docs/FEATURE-PARITY-KILAZ.md) describes incomplete and partial features; menu-name matches do not establish parity. Some recent tools, including the iBeacon cloner and IR sweeps, have mock tests but have not been verified on physical hardware. TV sweep codes are candidates and may perform actions other than power.

## Testing and development

```sh
./tests/run_all.sh
```

Host tests cover logic and mocked screens, not real radio or peripheral behavior. The [firmware build workflow](.github/workflows/compile-firmware.yml) compiles V2, V1 and CYD with pinned dependencies; a successful build is not a hardware test. See [build instructions](docs/BUILD.md) and [contributing](CONTRIBUTING.md).

## Responsible use

Use these tools only on systems you own or are explicitly authorized to test. Radio transmission and interference must comply with local law; authorization alone does not make jamming lawful. See [wireless safety guidance](docs/COMPETITION-WIRELESS.md).

## Security

Web OTA and WiGLE upload are disabled pending secure replacements. See [security guidance](SECURITY.md) for credential storage and remaining risks.

## License and credits

Based on [CiferTech/ESP32-DIV](https://github.com/cifertech/ESP32-DIV). The project is distributed under the [MIT License](LICENSE); third-party components have their own licenses and attribution in [docs/third-party](docs/third-party) and their source directories.
