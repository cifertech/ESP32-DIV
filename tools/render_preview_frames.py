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
import sys
from pathlib import Path

from PIL import Image, ImageDraw, ImageFont

SCREEN_W, SCREEN_H = 240, 320
SCALE = 3

# Colour tokens, copied from web/device/device.css.
C = {
    "bg": "#07090d",
    "panel": "#0f1319",
    "line": "#1e2430",
    "screen_bg": "#0a0c10",
    "screen_fg": "#e8edf5",
    "screen_ui": "#4a5464",
    "accent": "#ff9d2e",
    "green": "#37d67a",
    "red": "#ff4d4f",
    "cyan": "#35d0e0",
    "statusbar": "#1b2029",
    "border": "#2c333f",
    "cell": "#12161d",
    "selected": "#1d232d",
    "shell1": "#232a35",
    "shell2": "#12161d",
}

FONT_DIR = Path("/usr/share/fonts/truetype/dejavu")
DEVICE_JS = Path(__file__).resolve().parent.parent / "web" / "device" / "device.js"
MENU_JS = Path(__file__).resolve().parent.parent / "web" / "device" / "menu-data.js"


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


GLYPHS = {
    "wifi": "≈",
    "jammer": "≈!",
    "dialog": "▤",
    "setting": "⚙",
    "spoofer": "⌘",
    "analyzer": "≋",
    "stat": "▦",
    "question": "?",
}


def rounded_rect(draw: ImageDraw.ImageDraw, box, r, fill=None, outline=None, width=1):
    draw.rounded_rectangle(box, radius=r, fill=fill, outline=outline, width=width)


def status_bar(draw: ImageDraw.ImageDraw) -> None:
    """Status bar exactly as the preview renders it: battery shows N/A."""
    draw.rectangle([0, 0, SCREEN_W, 20], fill=C["statusbar"])
    draw.line([0, 20, SCREEN_W, 20], fill=C["border"])

    # Battery shell with no fill + "N/A" (unconfigured ADC pin on V2).
    draw.rounded_rectangle([7, 5, 27, 14], radius=2, outline=C["screen_fg"], width=1)
    draw.rectangle([27, 7, 29, 12], fill=C["screen_fg"])
    draw.text((31, 5), "N/A", font=font(9), fill="#98a2b3")

    # Temperature (right side)
    draw.text((SCREEN_W - 30, 6), "41°C", font=font(9), fill=C["green"])


def boot_frame(kind: str) -> Image.Image:
    img = Image.new("RGB", (SCREEN_W, SCREEN_H), "#000000")
    d = ImageDraw.Draw(img)
    cx, cy = SCREEN_W // 2, SCREEN_H // 2

    if kind == "loading":
        # Spinner ring: dashed circle in accent over a dark track.
        r = 22
        d.ellipse([cx - r, cy - r, cx + r, cy + r], outline="#2a3039", width=3)
        d.arc([cx - r, cy - r, cx + r, cy + r], start=-80, end=40,
              fill=C["accent"], width=3)
    else:
        # Logo disc
        r = 54
        d.ellipse([cx - r, cy - r, cx + r, cy + r], outline="#cfd6e2", width=2)
        sym = "◈"
        f = font(46)
        tw = d.textlength(sym, font=f)
        d.text((cx - tw / 2, cy - 38), sym, font=f, fill="#eef2f8")

        title = "ESP32-DIV"
        f2 = font(19, bold=True)
        tw = d.textlength(title, font=f2)
        d.text((cx - tw / 2, cy + 66), title, font=f2, fill="#dfe6ef")

        if kind == "version":
            for text, y, col, size in (
                ("by CiferTech", cy + 94, "#8b95a7", 12),
                ("preview · not firmware", cy + 114, "#6f7a8c", 10),
            ):
                f3 = font(size)
                tw = d.textlength(text, font=f3)
                d.text((cx - tw / 2, y), text, font=f3, fill=col)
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
        g = GLYPHS.get(item["icon"], "□")
        fg = font(15 if len(g) > 1 else 17)
        tw = d.textlength(g, font=fg)
        d.text((cx + 28 - tw / 2, cy + 6), g, font=fg, fill=C["accent"])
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
            col = C["accent"] if p == page else "#39404d"
            d.ellipse([dx + p * 8, 292, dx + p * 8 + 4, 296], fill=col)

    # footer
    d.text((10, 305), "◀ Back", font=font(8), fill=C["screen_ui"])
    tw = d.textlength(footer_right, font=font(8))
    d.text((SCREEN_W - 10 - tw, 305), footer_right, font=font(8),
           fill=C["screen_ui"])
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
        ("Calibration validates 12-bit ranges", "#ffb45c"),
        ("and requires fresh presses.", "#ffb45c"),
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
        ("01-boot-loading", compose(boot_frame("loading"), "Boot: spinner")),
        ("02-boot-logo", compose(boot_frame("logo"), "Boot: logo")),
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
    ]

    for name, img in frames:
        path = out_dir / f"{name}.png"
        img.save(path)

    # Contact sheet
    cols = 3
    rows = (len(frames) + cols - 1) // cols
    cw, ch = frames[0][1].size
    sheet = Image.new("RGB", (cols * cw, rows * ch), "#04060a")
    for i, (_, img) in enumerate(frames):
        sheet.paste(img, ((i % cols) * cw, (i // cols) * ch))
    sheet_path = out_dir / "00-contact-sheet.png"
    sheet.save(sheet_path)

    print(f"wrote {len(frames)} frames + contact sheet to {out_dir}")
    print(f"sheet: {sheet_path} ({sheet.size[0]}x{sheet.size[1]})")
    return 0


if __name__ == "__main__":
    sys.exit(main())
