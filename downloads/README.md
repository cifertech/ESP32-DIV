# Editable source bundles

These bundles contain the `ESP32-DIV` sketch sources, not a compiled firmware image.

- `ESP32-DIV-editable-source.zip` — sketch, headers, and pinned dependency manifest.
- `ESP32-DIV-editable-with-libraries.zip` — same source plus pinned Arduino library source archives and TFT_eSPI board setup profiles.

Both omit PCB files and old firmware/toolchain build artifacts. The library bundle still requires the ESP32 Arduino core 2.0.17. See `docs/BUILD.md` for build setup.

SHA-256:
- Source-only: `6ab96a4933ecc6c1a14109c1d833c3f822b14d212e5addeb37100c23b60b6b2b`
- With libraries: `db81763d27c60d76f2cdf37a0903f84290419705de4b38df95dd53c5273b947f`
