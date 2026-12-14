#!/usr/bin/env python3
"""Compare every generated boot-art pixel with the original firmware bitmap."""
import base64
import json
import re
from pathlib import Path

root = Path(__file__).resolve().parents[2]
icons = (root / 'ESP32-DIV/icon.h').read_text()
js = (root / 'web/device/boot-art.js').read_text()
art = json.loads(js.split(' = ', 1)[1].strip().removesuffix(';'))


def check_bitmap(symbol, width, height, uri):
    match = re.search(r'const unsigned char ' + re.escape(symbol) + r'\s*\[\]\s*PROGMEM\s*=\s*\{(.*?)\};', icons, re.S)
    assert match, symbol
    data = [int(x, 16) for x in re.findall(r'0x([0-9a-fA-F]{2})', match.group(1))]
    stride = (width + 7) // 8
    assert len(data) >= stride * height
    assert uri.startswith('data:image/svg+xml;base64,')
    svg = base64.b64decode(uri.split(',', 1)[1], validate=True).decode()
    path = re.search(r' d="([^"]+)"', svg)
    assert path, symbol
    pixels = set()
    segments = re.findall(r'M(\d+) (\d+)h(\d+)v1h-(\d+)z', path.group(1))
    assert segments and ''.join(f'M{x} {y}h{w}v1h-{w2}z' for x,y,w,w2 in segments) == path.group(1)
    for x, y, w, w2 in segments:
        x, y, w, w2 = map(int, (x, y, w, w2))
        assert w == w2 and y < height and x + w <= width
        pixels.update((i, y) for i in range(x, x + w))
    expected = {(x, y) for y in range(height) for x in range(width)
                if data[y * stride + x // 8] & (0x80 >> (x % 8))}
    assert pixels == expected, f'{symbol} pixels differ from firmware'

assert len(art['loading']) == 10
for i, frame in enumerate(art['loading'], 1):
    check_bitmap(f'bitmap_icon_skull_loading_{i}', 100, 120, frame)
check_bitmap('bitmap_icon_cifer', 150, 150, art['logo'])
print('All ten skull frames and the logo match firmware bitmap pixels')

# The preview used to load cached CSS/JS while serving the updated HTML.
html = (root / 'web/device/index.html').read_text()
app = (root / 'web/device/device.js').read_text()
assert 'device.js?v=original-skull-2' in html
assert 'device.css?v=original-skull-2' in html
assert './boot-art.js?v=original-skull-2' in app
assert "'boot-glow'" not in app and "'boot-ring'" not in app
