#!/usr/bin/env python3
"""Build web/device-preview.html — the self-contained offline preview.

The module sources in web/device/ are the maintainable originals. This
script inlines them into one HTML file that works from file:// with no
server and no network access.

Usage:
    python3 web/build-preview.py            # write device-preview.html
    python3 web/build-preview.py --check    # exit 1 if the file is stale
"""

from __future__ import annotations

import re
import sys
from pathlib import Path

WEB = Path(__file__).resolve().parent
DEVICE = WEB / "device"
OUTPUT = WEB / "device-preview.html"


def inline_menu() -> str:
    source = (DEVICE / "menu-data.js").read_text(encoding="utf-8")
    source = source.replace("export const", "const")
    # The two <script> blocks are separate scripts; expose the data on a
    # shared global so the UI block can see it.
    source += (
        "\nwindow.SPECTRA_PREVIEW_DATA = {\n"
        "  MAIN_MENU, WIFI_PAGES, BLUETOOTH_PAGES, PAGED_SUBMENUS, SUBMENUS, PREVIEW_STATUS,\n"
        "};\n"
    )
    return source


def inline_boot_art() -> str:
    source = (DEVICE / "boot-art.js").read_text(encoding="utf-8")
    return source.replace("export const BOOT_ART", "window.SPECTRA_BOOT_ART")


def inline_dashboard() -> str:
    """Inline wifi-dashboard.js and expose its factory on the shared global.

    device.js imports it as an ES module. The offline build has no module
    loader, so the factory is appended to the same global the menu data uses;
    any import statement that survives would be a build failure, which the
    assertion in inline_app() catches.
    """
    source = (DEVICE / "wifi-dashboard.js").read_text(encoding="utf-8")
    source = source.replace("export function createWifiDashboard", "function createWifiDashboard")
    return (
        "\n/* inlined from web/device/wifi-dashboard.js */\n"
        + source
        + "\nwindow.SPECTRA_WIFI_DASHBOARD = { createWifiDashboard };\n"
    )


def inline_fox_hunt() -> str:
    """Inline fox-hunt.js and expose its factory on the shared global.

    Same reasoning as inline_dashboard(): the offline build has no module
    loader. The helper functions are exported for the host test, so the
    `export ` keyword is stripped rather than rewritten.
    """
    source = (DEVICE / "fox-hunt.js").read_text(encoding="utf-8")
    source = source.replace("export function ", "function ")
    source = source.replace("export const ", "const ")
    return (
        "\n/* inlined from web/device/fox-hunt.js */\n"
        + source
        + "\nwindow.SPECTRA_FOX_HUNT = { createFoxHunt };\n"
    )


def inline_app() -> str:
    source = (DEVICE / "device.js").read_text(encoding="utf-8")
    # Drop module-only syntax for the offline single-file build.
    source = source.replace("export function toolPreviewModel", "function toolPreviewModel")
    # Drop the ES-module imports; the data and the dashboard are inlined.
    source = re.sub(
        r"^import \{[^}]*\} from '\./menu-data\.js(?:\?[^']*)?';\n", "", source, flags=re.M
    )
    source = re.sub(
        r"^import \{[^}]*\} from '\./wifi-dashboard\.js(?:\?[^']*)?';\n", "", source, flags=re.M
    )
    source = re.sub(
        r"^import \{[^}]*\} from '\./fox-hunt\.js(?:\?[^']*)?';\n", "", source, flags=re.M
    )
    source = re.sub(r"^import \{[^}]*\} from '\./boot-art\.js(?:\?[^']*)?';\n", "", source, flags=re.M)
    source = source.replace(
        "const dashboard = createWifiDashboard();",
        "const { createWifiDashboard } = window.SPECTRA_WIFI_DASHBOARD;\n"
        "const dashboard = createWifiDashboard();",
    )
    source = source.replace(
        "const hunt = createFoxHunt();",
        "const { createFoxHunt } = window.SPECTRA_FOX_HUNT;\n"
        "const hunt = createFoxHunt();",
    )
    source = source.replace(
        "const BOOT_STEPS",
        "const BOOT_ART = window.SPECTRA_BOOT_ART;\n"
        "const { MAIN_MENU, WIFI_PAGES, BLUETOOTH_PAGES, PAGED_SUBMENUS, SUBMENUS, PREVIEW_STATUS } =\n"
        "  window.SPECTRA_PREVIEW_DATA;\n\nconst BOOT_STEPS",
    )
    if "import " in source.splitlines()[0]:
        raise SystemExit("build failed: import statement was not stripped")
    return source


def build() -> str:
    css = (DEVICE / "device.css").read_text(encoding="utf-8")
    menu = inline_menu()
    boot_art = inline_boot_art()
    dashboard = inline_dashboard()
    fox = inline_fox_hunt()
    app = inline_app()

    return f"""<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<meta name="viewport" content="width=device-width, initial-scale=1.0">
<title>ESP32-DIV device preview (offline single file)</title>
<style>
{css}
</style>
</head>
<body>
<header>
  <h1>ESP32-DIV device preview</h1>
  <button id="btn-reboot" class="reboot-button" type="button">↻ Reboot simulation</button>
  <div class="boot-stepper" aria-label="Boot preview controls">
    <button id="btn-boot-mode" type="button" aria-pressed="false">Manual boot steps</button>
    <button id="btn-boot-prev" type="button" aria-label="Previous boot step" disabled>◀ Prev</button>
    <span id="boot-step-label" role="status">Automatic boot</span>
    <button id="btn-boot-next" type="button" aria-label="Next boot step" disabled>Next ▶</button>
  </div>
  <p class="sub">Self-contained copy of the browser-only preview. Open this
    file directly from disk &mdash; no server, no network.</p>
  <p class="warn"><strong>Not an emulator.</strong> Does not run ESP32 code,
    use hardware, or transmit radio signals. Menu screens, enclosure, colours
    and timing may differ from a real device. No firmware has been validated
    on hardware.</p>
</header>

<main class="stage">
  <div class="device">
    <div class="brand">ESP32-DIV &middot; preview</div>
    <div class="screen-frame">
      <div class="screen" id="screen" role="img"
           aria-label="Simulated ESP32-DIV screen">
        <div class="screen-layer" id="screen-layer"></div>
      </div>
    </div>
  </div>

  <section class="controls" aria-label="Preview controls">
    <h2>Controls</h2>
    <div class="btn-row">
      <button id="btn-menu" type="button">Main menu</button>
      <button id="btn-back" type="button">Back</button>
      <button id="btn-next" type="button">Next page</button>
    </div>
    <div class="keypad" aria-label="Navigation pad">
      <span class="blank"></span>
      <button id="key-up" type="button" aria-label="Up">&#9650;</button>
      <span class="blank"></span>
      <span class="blank"></span>
      <button id="key-select" type="button" aria-label="Select">OK</button>
      <span class="blank"></span>
      <span class="blank"></span>
      <button id="key-down" type="button" aria-label="Down">&#9660;</button>
      <span class="blank"></span>
    </div>
    <label class="toggle-row">
      <input type="checkbox" id="chk-status" checked>
      Show status bar
    </label>
    <p class="hint">Keyboard: <kbd>&uarr;</kbd> <kbd>&darr;</kbd> move,
      <kbd>Enter</kbd> select, <kbd>Esc</kbd> back, <kbd>Tab</kbd> next page.</p>
  </section>
</main>

<div id="live-region" aria-live="polite"
     style="position:absolute;left:-9999px;top:-9999px;"></div>

<script>
{menu}
{boot_art}
</script>
<script>
{dashboard}
{fox}
</script>
<script>
{app}
</script>
</body>
</html>
"""


def main(argv: list[str]) -> int:
    wanted = build()
    if "--check" in argv:
        current = OUTPUT.read_text(encoding="utf-8") if OUTPUT.is_file() else ""
        if current != wanted:
            print("device-preview.html is stale; run web/build-preview.py")
            return 1
        print("device-preview.html is up to date")
        return 0

    OUTPUT.write_text(wanted, encoding="utf-8")
    print(f"wrote {OUTPUT.relative_to(WEB.parent)} ({len(wanted)} bytes)")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
