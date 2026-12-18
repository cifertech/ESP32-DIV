#!/usr/bin/env python3
"""Render still frames of the device preview for documentation.

The browser UI in web/device/ is the real implementation; this script is a
faithful *static* re-drawing of it (same menu data, same colour tokens from
device.css, same 240x320 screen geometry) so the screenshots can be
produced without a browser. It is a design/review aid, not a test.

Run: /path/to/python render_frames.py OUTDIR
Requires Pillow (pip install pillow).
"""

from __future__ import annotations

import json
import re
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

SCREEN_W, SCREEN_H = 240, 320
SCALE = 3

# Colour tokens, copied from web/device/device.css.
C = {
    # Navy + black, equal to ESP32-DIV/shared.h after the 5-6-5 round trip:
    #   BG_Dark 0x0842 -> #080810     FG_Dark 0x10C6 -> #101831
    #   LINE_Dark 0x218B -> #20305a   ICON_Dark 0x3BBD -> #3975ee
    # theme_test.mjs checks the firmware side; preview_artwork_test.mjs checks
    # that this table still agrees with it, so a screenshot cannot drift.
    "bg": "#05070d",
    "panel": "#0b101c",
    "line": "#20305a",
    "screen_bg": "#080810",
    "screen_fg": "#e8edf5",
    "screen_ui": "#4a5d83",
    "accent": "#3975ee",
    "warn": "#9db8ff",
    "green": "#37d67a",
    "red": "#ff4d4f",
    "cyan": "#35d0e0",
    "statusbar": "#0b1120",
    "border": "#20305a",
    "cell": "#10162a",
    "selected": "#1a2440",
    "shell1": "#232a35",
    "shell2": "#12161d",
}

FONT_DIR = Path("/usr/share/fonts/truetype/dejavu")
REPO = Path(__file__).resolve().parent.parent
DEVICE_JS = REPO / "web" / "device" / "device.js"
MENU_JS = REPO / "web" / "device" / "menu-data.js"
ICON_H = REPO / "ESP32-DIV" / "icon.h"
SHARED_H = REPO / "ESP32-DIV" / "shared.h"


def font(size: int, mono: bool = True, bold: bool = False) -> ImageFont.FreeTypeFont:
    if mono:
        name = "DejaVuSansMono-Bold.ttf" if bold else "DejaVuSansMono.ttf"
    else:
        name = "DejaVuSans-Bold.ttf" if bold else "DejaVuSans.ttf"
    return ImageFont.truetype(str(FONT_DIR / name), size)


def load_menu_data() -> dict:
    """Parse the plain data literals out of menu-data.js.

    The file is small and deliberately data-only, so a tiny regex parse is
    enough and avoids needing a JS runtime in the renderer.
    """
    src = MENU_JS.read_text(encoding="utf-8")
    import re

    data = {}

    def grab_array(name: str) -> list[str]:
        m = re.search(rf"export const {name} = \[(.*?)\n\];", src, re.S)
        if not m:
            return []
        return re.findall(r"'((?:[^'\\]|\\.)*)'", m.group(1))

    data["MAIN"] = [
        {"label": lab, "icon": ico}
        for lab, ico in re.findall(
            r"\{ label: '([^']*)', icon: '([^']*)' \}", src
        )
    ]
    m = re.search(r"export const WIFI_PAGES = \[(.*?)\n\];", src, re.S)
    if m:
        pages = re.findall(r"\[(.*?)\]", m.group(1), re.S)
        data["WIFI_PAGES"] = [
            re.findall(r"'((?:[^'\\]|\\.)*)'", p) for p in pages
        ]
    m = re.search(r"export const BLUETOOTH_PAGES = \[(.*?)\n\];", src, re.S)
    if m:
        pages = re.findall(r"\[(.*?)\]", m.group(1), re.S)
        data["BLUETOOTH_PAGES"] = [
            re.findall(r"'((?:[^'\\]|\\.)*)'", p) for p in pages
        ]

    # Fail loudly on a parse that found nothing. The previous behaviour was to
    # return empty lists, which rendered blank screens into a committed docs
    # image while still exiting 0 — a broken picture that looks plausible.
    expected = {
        "MAIN": 8,
        "WIFI_PAGES": 2,
        "BLUETOOTH_PAGES": 2,
    }
    problems = []
    for key, minimum in expected.items():
        got = len(data.get(key) or [])
        if got < minimum:
            problems.append(f"{key}: parsed {got} entries, expected >= {minimum}")
    for key in ("WIFI_PAGES", "BLUETOOTH_PAGES"):
        pages = data.get(key) or []
        for i, page in enumerate(pages):
            # The device draws an 8-tile page. Every page but the last is full;
            # the last holds the remainder (WPS/ARP/Karma is 3, Skimmer is 1).
            if i < len(pages) - 1 and len(page) != 8:
                problems.append(
                    f"{key}[{i}]: {len(page)} entries, expected a full page of 8"
                )
            elif not 1 <= len(page) <= 8:
                problems.append(
                    f"{key}[{i}]: {len(page)} entries, expected 1..8"
                )
    if problems:
        raise SystemExit(
            "menu-data.js did not parse as expected:\n  "
            + "\n  ".join(problems)
            + "\nThe renderer refuses to emit blank preview frames. "
            "Update the parser in tools/render_preview_frames.py."
        )
    return data


# menu-data.js names the bitmap each cell draws, and every one of those names
# exists in ESP32-DIV/icon.h at 16x16. The firmware calls
# tft.drawBitmap(ix, iy, icon, kIconSize, kIconSize, iconColor) with them, so
# the preview uses the same arrays rather than a stand-in symbol.
ICON_NAMES = {
    "wifi": "wifi",
    "jammer": "jammer",
    "dialog": "dialog",
    "setting": "setting",
    "spoofer": "spoofer",
    "analyzer": "analyzer",
    "stat": "stat",
    "question": "question",
}
MENU_ICON_PX = 16


def rounded_rect(draw: ImageDraw.ImageDraw, box, r, fill=None, outline=None, width=1):
    draw.rounded_rectangle(box, radius=r, fill=fill, outline=outline, width=width)


def status_bar(draw: ImageDraw.ImageDraw) -> None:
    """The five fields utils.cpp:drawStatusBar() paints, left to right.

    battery + percent, BLE icon + count, Wi-Fi bars, temperature, SD icon.
    On the default V2 profile there is no battery ADC pin, so the firmware
    prints "N/A" -- and the preview has no radio, so both scan counts are 0.
    """
    draw.rectangle([0, 0, SCREEN_W, 20], fill=C["statusbar"])
    draw.line([0, 20, SCREEN_W, 20], fill=C["border"])

    f9 = font(9)

    # Battery shell, no fill, "N/A" beside it.
    draw.rounded_rectangle([7, 5, 27, 14], radius=2, outline=C["screen_fg"], width=1)
    draw.rectangle([27, 7, 29, 12], fill=C["screen_fg"])
    draw.text((31, 5), "N/A", font=f9, fill="#98a2b3")

    # BLE: a glyph plus the count, dim because nothing was scanned.
    draw.text((120, 5), "\u16d7", font=f9, fill="#ffffff")
    draw.text((132, 6), "0", font=font(8), fill="#aab3c2")

    # Wi-Fi: four bars at 3/6/9/12, all unlit.
    bx = 150
    for i in range(4):
        draw.rectangle([bx + i * 5, 15 - (i + 1) * 3, bx + i * 5 + 3, 15],
                       fill="#3a4354")

    # Temperature.
    draw.text((SCREEN_W - 62, 6), "41\u00b0C", font=font(8), fill=C["green"])

    # SD: hollow, because no card is mounted.
    draw.rectangle([SCREEN_W - 13, 5, SCREEN_W - 5, 15],
                   outline="#5a6478", width=1)


def _bitmap_from_icon_h(name: str, w: int, h: int) -> Image.Image:
    """Decode a 1bpp XBM from ESP32-DIV/icon.h.

    The firmware draws these with tft.drawBitmap(), i.e. MSB-first, one bit
    per pixel, rows padded to a byte. Re-decoding the real arrays is the only
    way the preview can show the artwork the device actually shows; drawing
    an approximation would be a picture of something that does not exist.
    """
    src = ICON_H.read_text()
    symbol = name if name.startswith("bitmap_") else f"bitmap_icon_{name}"
    # Match the whole declaration: "wifi" is a prefix of "wifi2" and
    # "wifi_jammer", so an unanchored search finds the wrong array.
    start = src.index(f"const unsigned char {symbol} []")
    body = src[start:src.index("};", start)]
    data = [int(v, 16) for v in re.findall(r"0x([0-9A-Fa-f]{2})", body)]
    stride = (w + 7) // 8
    need = stride * h
    if len(data) < need:
        raise ValueError(f"{name}: {len(data)} bytes, need {need} for {w}x{h}")
    img = Image.new("1", (w, h), 0)
    px = img.load()
    for y in range(h):
        row = y * stride
        for x in range(w):
            if data[row + (x >> 3)] & (0x80 >> (x & 7)):
                px[x, y] = 1
    return img


def _tint(mask: Image.Image, colour: str) -> Image.Image:
    """Recolour a 1-bit mask, keeping transparent background."""
    out = Image.new("RGBA", mask.size, (0, 0, 0, 0))
    solid = Image.new("RGBA", mask.size, colour)
    out.paste(solid, (0, 0), mask)
    return out


def _firmware_version() -> str:
    m = re.search(r'#define\s+ESP32DIV_VERSION\s+"([^"]+)"', SHARED_H.read_text())
    return m.group(1) if m else ""


BOOT_LOGO_W = BOOT_LOGO_H = 150      # displayLogo(): 150x150
SKULL_W, SKULL_H = 100, 120          # loading(): 100x120


def boot_frame(kind: str) -> Image.Image:
    """The two screens the firmware shows at power-on.

    Mirrors utils.cpp:

      loading()       bitmap_icon_skull_loading_N, 100x120, centred
      displayLogo()   bitmap_icon_cifer 150x150 at (45, 65), then
                      "ESP32-DIV" / "by CiferTech" / ESP32DIV_VERSION

    Colours are TFT_WHITE on TFT_BLACK: displayLogo() is called with
    TFT_WHITE and the loader with UI_ICON, both light on black.
    """
    img = Image.new("RGB", (SCREEN_W, SCREEN_H), "#000000")
    d = ImageDraw.Draw(img)

    if kind == "loading":
        # First frame of the spinner, centred: (240-100)/2, (320-120)/2.
        skull = _tint(_bitmap_from_icon_h("bitmap_icon_skull_loading_1", SKULL_W, SKULL_H),
                      "#e8edf5")
        img.paste(skull, ((SCREEN_W - SKULL_W) // 2, (SCREEN_H - SKULL_H) // 2), skull)
        return img

    # displayLogo(): logoY = (320-150)/2 - 20 = 65
    logo_y = (SCREEN_H - BOOT_LOGO_H) // 2 - 20
    logo = _tint(_bitmap_from_icon_h("bitmap_icon_cifer", BOOT_LOGO_W, BOOT_LOGO_H), "#ffffff")
    img.paste(logo, ((SCREEN_W - BOOT_LOGO_W) // 2, logo_y), logo)

    # Text is drawn with tft.setTextFont(1) at size 2 then size 1, which is a
    # small bitmap font; the preview uses a monospace face at a similar scale.
    f_name = font(13, bold=True)
    name = "ESP32-DIV"
    d.text(((SCREEN_W - d.textlength(name, font=f_name)) / 2, logo_y + BOOT_LOGO_H + 10),
           name, font=f_name, fill="#ffffff")

    f_small = font(10)
    by = "by CiferTech"
    d.text(((SCREEN_W - d.textlength(by, font=f_small)) / 2, logo_y + BOOT_LOGO_H + 30),
           by, font=f_small, fill="#c9d2de")

    if kind == "version":
        # displayLogo() puts the version at textY += 50 after the by-line.
        # The origin marker below is the preview's own caption -- kept at the
        # bottom edge so it never collides with firmware content.
        ver = _firmware_version()
        if ver:
            f_ver = font(10)
            d.text(((SCREEN_W - d.textlength(ver, font=f_ver)) / 2, logo_y + BOOT_LOGO_H + 62),
                   ver, font=f_ver, fill="#ffffff")
        note = "preview · not firmware"
        d.text(((SCREEN_W - d.textlength(note, font=f_small)) / 2, SCREEN_H - 14),
               note, font=f_small, fill="#6f7a8c")
    return img


def main_menu(selected: int, items: list[dict]) -> Image.Image:
    img = Image.new("RGB", (SCREEN_W, SCREEN_H), C["screen_bg"])
    d = ImageDraw.Draw(img)
    status_bar(d)

    cols, cell_w, cell_h = 4, 56, 54
    x0, y0 = 8, 30
    for i, item in enumerate(items):
        col, row = i % cols, i // cols
        cx = x0 + col * cell_w
        cy = y0 + row * cell_h
        sel = i == selected
        if sel:
            rounded_rect(d, [cx, cy, cx + cell_w - 4, cy + cell_h - 6], 5,
                         fill=C["selected"])
        # icon tile
        rounded_rect(d, [cx + 15, cy + 3, cx + 41, cy + 29], 5,
                     fill=C["cell"], outline=C["accent"] if sel else C["border"])
        name = ICON_NAMES.get(item["icon"])
        if name:
            icon = _bitmap_from_icon_h(name, MENU_ICON_PX, MENU_ICON_PX)
            # 16x16 at 2x keeps the bitmap's pixel edges, the way a real TFT
            # renders it, instead of smoothing it into something else.
            icon = icon.resize((MENU_ICON_PX * 2, MENU_ICON_PX * 2), Image.NEAREST)
            tinted = _tint(icon, C["accent"])
            img.paste(tinted, (cx + 12, cy + 2), tinted)
        # label
        fl = font(8)
        tw = d.textlength(item["label"], font=fl)
        d.text((cx + 28 - tw / 2, cy + 34), item["label"], font=fl,
               fill=C["screen_fg"])
    return img


def list_screen(title: str, items: list[str], selected: int, page: int,
                pages: int, footer_right: str) -> Image.Image:
    img = Image.new("RGB", (SCREEN_W, SCREEN_H), C["screen_bg"])
    d = ImageDraw.Draw(img)
    status_bar(d)

    d.text((8, 28), title, font=font(9), fill=C["screen_ui"])
    d.line([8, 42, SCREEN_W - 8, 42], fill=C["border"])

    y = 46
    for i, item in enumerate(items):
        sel = i == selected
        if sel:
            rounded_rect(d, [6, y, SCREEN_W - 6, y + 19], 3, fill=C["accent"])
        d.text((11, y + 4), f"{i + 1:02d}", font=font(8),
               fill="#4a3a1d" if sel else C["screen_ui"])
        d.text((30, y + 3), item, font=font(9),
               fill="#10130f" if sel else C["screen_fg"])
        y += 20

    # page dots
    if pages > 1:
        total_w = pages * 8
        dx = SCREEN_W / 2 - total_w / 2 + 2
        for p in range(pages):
            col = C["accent"] if p == page else "#2a3752"
            d.ellipse([dx + p * 8, 292, dx + p * 8 + 4, 296], fill=col)

    # footer
    d.text((10, 305), "◀ Back", font=font(8), fill=C["screen_ui"])
    tw = d.textlength(footer_right, font=font(8))
    d.text((SCREEN_W - 10 - tw, 305), footer_right, font=font(8),
           fill=C["screen_ui"])
    return img


def karma_screen() -> Image.Image:
    """The live WiFi dashboard (wifi.cpp:drawDashboard), as a still.

    A still cannot show the counters moving; the point of this frame is the
    layout -- three stat cards, the AP line, the Top line with signal bars,
    and the activity log -- so a reader knows what to look for in the
    interactive preview at web/device/.
    """
    img = Image.new("RGB", (SCREEN_W, SCREEN_H), C["screen_bg"])
    d = ImageDraw.Draw(img)
    status_bar(d)

    f6, f7, f8, f13 = font(6), font(7), font(8), font(13, bold=True)

    d.text((6, 26), "LIVE", font=font(7, bold=True), fill=C["green"])
    d.text((6, 36), "Karma Attack", font=f8, fill=C["screen_ui"])

    # Three stat cards.
    cards = [("SSIDS", "14", C["screen_fg"]), ("RATE", "21", C["accent"]),
             ("CLIENTS", "2", C["green"])]
    cw, gap, x0, y0 = 72, 4, 6, 50
    for i, (label, value, col) in enumerate(cards):
        x = x0 + i * (cw + gap)
        d.rounded_rectangle([x, y0, x + cw, y0 + 40], radius=3,
                            fill=C["cell"], outline=C["border"])
        tw = d.textlength(value, font=f13)
        d.text((x + cw / 2 - tw / 2, y0 + 6), value, font=f13, fill=col)
        lw = d.textlength(label, font=f6)
        d.text((x + cw / 2 - lw / 2, y0 + 27), label, font=f6, fill=C["screen_ui"])

    # AP line, then Top line with bars.
    d.text((6, 98), "AP: xfinitywifi", font=f8, fill=C["screen_fg"])
    d.text((6, 112), "Top: xfinitywifi", font=f8, fill=C["accent"])
    bx = SCREEN_W - 30
    for i in range(4):
        lit = i < 3
        d.rectangle([bx + i * 5, 128 - (i + 1) * 3, bx + i * 5 + 3, 128],
                    fill=C["accent"] if lit else "#2a3752")

    # Activity log.
    d.text((6, 138), "ACTIVITY", font=f6, fill=C["screen_ui"])
    d.line([6, 147, SCREEN_W - 6, 147], fill=C["border"])
    rows = [
        ("[+] LIVE - answering probes", C["green"]),
        ('[~] probe "HOME-2.4G" -42dBm', C["screen_fg"]),
        ('[~] probe "xfinitywifi" -61dBm', C["screen_fg"]),
        ("[+] AP: xfinitywifi up", C["green"]),
        ("[*] hopping ch 11", C["screen_ui"]),
        ("[+] 2 clients associated", C["green"]),
    ]
    y = 154
    for text, col in rows:
        d.text((6, y), text, font=f7, fill=col)
        y += 12

    # Start/Stop + Add controls.
    d.rounded_rectangle([6, 250, 118, 268], radius=3, fill="#8a2330")
    d.text((46, 254), "Stop", font=f8, fill="#ffffff")
    d.rounded_rectangle([124, 250, 234, 268], radius=3, outline=C["border"])
    tw = d.textlength("Add", font=f8)
    d.text((124 + (110 - tw) / 2, 254), "Add", font=f8, fill=C["screen_fg"])

    d.text((6, 290), "\u25c0 Back", font=f8, fill=C["screen_fg"])
    return img


def fox_hunt_screen() -> Image.Image:
    """The Fox Hunt screen (FoxHuntScreen.cpp), as a still.

    Mid-walk: the target is close, the trend says warmer. A still cannot show
    the number climbing, so the arrow and the word are the point -- they are
    the only directional information the device can give, because one antenna
    cannot resolve a bearing.
    """
    img = Image.new("RGB", (SCREEN_W, SCREEN_H), C["screen_bg"])
    d = ImageDraw.Draw(img)
    status_bar(d)

    f6, f7, f8 = font(6), font(7), font(8)
    f26 = font(26, bold=True)

    d.text((8, 30), "TARGET", font=f6, fill=C["screen_ui"])
    d.text((8, 40), "00:00:5E:00:53:AA", font=f8, fill=C["accent"])

    d.text((8, 62), "SIGNAL", font=f6, fill=C["screen_ui"])
    d.text((10, 74), "-46", font=f26, fill=C["accent"])
    d.text((10 + d.textlength("-46", font=f26) + 3, 92), "dBm", font=f7,
           fill=C["screen_ui"])

    # Signal bars: 4 of 4.
    bx = SCREEN_W - 42
    for i in range(4):
        h = 6 + i * 5
        d.rectangle([bx + i * 8, 96 - h, bx + i * 8 + 6, 96],
                    fill=C["accent"])

    d.text((8, 128), "WARMER  >>", font=font(10, bold=True), fill=C["accent"])

    d.text((8, 152), "ch 9   hits 112", font=f7, fill=C["screen_ui"])
    d.text((8, 164), "best -42 dBm", font=f7, fill=C["screen_ui"])

    d.rounded_rectangle([8, 182, 78, 196], radius=2, outline=C["accent"])
    d.text((13, 185), "VERY CLOSE", font=f7, fill=C["accent"])

    d.text((8, 214), "Simulated walk toward the target.", font=f6,
           fill=C["screen_ui"])
    d.text((8, 224), "No radio. MAC is RFC 7042 documentation.", font=f6,
           fill="#5a6478")

    d.rounded_rectangle([6, 250, 118, 268], radius=3, fill="#8a2330")
    d.text((46, 254), "Stop", font=f8, fill="#ffffff")

    d.text((6, 290), "\u25c0 Back", font=f8, fill=C["screen_fg"])
    return img


def feature_screen(name: str) -> Image.Image:
    img = Image.new("RGB", (SCREEN_W, SCREEN_H), C["screen_bg"])
    d = ImageDraw.Draw(img)
    status_bar(d)

    d.text((8, 28), name, font=font(9), fill=C["screen_ui"])
    d.line([8, 42, SCREEN_W - 8, 42], fill=C["border"])

    d.text((8, 54), name, font=font(10), fill=C["accent"])
    lines = [
        ("Touch the four targets.", C["screen_fg"]),
        ("Preview only — nothing is saved.", C["screen_ui"]),
        ("", C["screen_ui"]),
        ("Calibration validates 12-bit ranges", C["warn"]),
        ("and requires fresh presses.", C["warn"]),
    ]
    y = 74
    for text, col in lines:
        if text:
            d.text((8, y), text, font=font(8), fill=col)
        y += 15

    rounded_rect(d, [8, 286, 52, 300], 3, fill=None, outline=C["border"])
    d.text((13, 287), "◀ Back", font=font(8), fill=C["screen_ui"])
    return img


def compose(dev: Image.Image, caption: str) -> Image.Image:
    """Put the 240x320 screen inside the device shell with a caption."""
    # Screen is 240x320 scaled to 272x363 and pasted at y=48, so it ends at
    # y=411; the caption needs to sit below that.
    shell_w, shell_h = 320, 470
    out = Image.new("RGB", (shell_w, shell_h), C["bg"])
    d = ImageDraw.Draw(out)

    # shell body
    rounded_rect(d, [10, 10, shell_w - 10, shell_h - 10], 26,
                 fill=C["shell1"], outline="#313a49")
    # brand
    brand = "ESP32-DIV · PREVIEW"
    fb = font(9)
    tw = d.textlength(brand, font=fb)
    d.text(((shell_w - tw) / 2, 22), brand, font=fb, fill="#6f7a8c")

    # screen bezel (7px padding around the scaled panel)
    rounded_rect(d, [17, 40, shell_w - 17, 48 + 363 + 7], 9,
                 fill="#05070a", outline="#2a323f")

    screen = dev.resize((272, 363), Image.LANCZOS)
    out.paste(screen, (24, 48))

    fc = font(11)
    tw = d.textlength(caption, font=fc)
    d.text(((shell_w - tw) / 2, shell_h - 34), caption, font=fc, fill="#8b95a7")
    return out


def main() -> int:
    out_dir = Path(sys.argv[1]) if len(sys.argv) > 1 else Path("/tmp/frames")
    out_dir.mkdir(parents=True, exist_ok=True)

    data = load_menu_data()
    main_items = data.get("MAIN") or [{"label": f"Item{i}", "icon": "dialog"}
                                      for i in range(8)]
    wifi_pages = data.get("WIFI_PAGES") or [["Packet Monitor"], ["WPS Scanner"]]
    bt_pages = data.get("BLUETOOTH_PAGES") or [["BLE Jammer"], ["Skimmer Detect"]]

    frames = [
        ("01-boot-loading", compose(boot_frame("loading"),
                                    "Boot: skull loader (frame 1/10)")),
        ("02-boot-logo", compose(boot_frame("logo"),
                                     "Boot: logo (bitmap_icon_cifer)")),
        ("03-boot-version", compose(boot_frame("version"),
                                    "Boot: version · not firmware")),
        ("04-main-menu", compose(main_menu(0, main_items),
                                 "Main menu · WiFi selected")),
        ("05-main-about", compose(main_menu(7, main_items),
                                  "Main menu · About selected")),
        ("06-wifi-p1", compose(
            list_screen("WiFi", wifi_pages[0], 2, 0, len(wifi_pages), "Exit ▶"),
            "WiFi page 1/2 · WiFi Deauther")),
        ("07-wifi-p2", compose(
            list_screen("WiFi", wifi_pages[1], 0, 1, len(wifi_pages), "Exit ▶"),
            "WiFi page 2/2 · WPS Scanner")),
        ("08-bluetooth", compose(
            list_screen("Bluetooth", bt_pages[0], 0, 0, len(bt_pages), "Exit ▶"),
            "Bluetooth page 1/2")),
        ("09-calibrate", compose(feature_screen("Touch Calibrate"),
                                 "Touch Calibrate · preview only")),
        ("10-karma-live", compose(karma_screen(),
                                  "Karma WiFi · live dashboard")),
        ("11-fox-hunt", compose(fox_hunt_screen(),
                                "Fox Hunt · live signal")),
    ]

    for name, img in frames:
        path = out_dir / f"{name}.png"
        img.save(path)

    # Contact sheet, under the name the README already links to. It used to
    # be written as 00-contact-sheet.png only, so the README's
    # docs/images/preview-frames.png went stale and showed a boot screen
    # drawn from an invented logo rather than the firmware's own bitmap.
    cols = 3
    rows = (len(frames) + cols - 1) // cols
    cw, ch = frames[0][1].size
    sheet = Image.new("RGB", (cols * cw, rows * ch), "#04060a")
    for i, (_, img) in enumerate(frames):
        sheet.paste(img, ((i % cols) * cw, (i // cols) * ch))
    for sheet_name in ("preview-frames.png", "00-contact-sheet.png"):
        sheet.save(out_dir / sheet_name)

    print(f"wrote {len(frames)} frames + contact sheet to {out_dir}")
    print(f"sheet: {out_dir / 'preview-frames.png'} ({sheet.size[0]}x{sheet.size[1]})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
