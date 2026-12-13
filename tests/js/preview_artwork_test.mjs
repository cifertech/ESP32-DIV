/* The device preview must draw the firmware's own artwork.
 *
 * Regression: tools/render_preview_frames.py drew a boot screen consisting of
 * a circle and a diamond, and menu icons as Unicode symbols (≈, ⚙, ⌘). None of
 * those exist in the firmware. The real boot screen is
 * ESP32-DIV/icon.h:bitmap_icon_cifer (150x150) with "ESP32-DIV", "by
 * CiferTech" and ESP32DIV_VERSION, and the loader is
 * bitmap_icon_skull_loading_1..10 (100x120). The menu cells draw
 * 16x16 bitmaps by name.
 *
 * These checks read the firmware and the renderer as text. They catch the
 * failure that actually happened -- artwork invented rather than decoded --
 * without needing Pillow, so they run in the plain host test suite.
 */
import { readFileSync } from "node:fs";

const ROOT = new URL("../../", import.meta.url);
const read = (p) => readFileSync(new URL(p, ROOT), "utf8");

let checks = 0;
function check(ok, msg) {
  if (!ok) throw new Error(msg);
  checks++;
}

const iconH = read("ESP32-DIV/icon.h");
const sharedH = read("ESP32-DIV/shared.h");
const utilsCpp = read("ESP32-DIV/utils.cpp");
const renderer = read("tools/render_preview_frames.py");
const readme = read("README.md");

/* —— the firmware artwork this preview claims to show —— */

// displayLogo() draws this at 150x150, so the array must hold at least that.
{
  const start = iconH.indexOf("const unsigned char bitmap_icon_cifer []");
  check(start !== -1, "icon.h must define bitmap_icon_cifer (the boot logo)");
  const body = iconH.slice(start, iconH.indexOf("};", start));
  const bytes = body.match(/0x[0-9A-Fa-f]{2}/g) || [];
  const need = Math.ceil(150 / 8) * 150;
  check(bytes.length >= need,
    `bitmap_icon_cifer holds ${bytes.length} bytes, ${need} needed for 150x150`);
}

// The loader animates these ten frames at 100x120.
for (let i = 1; i <= 10; i++) {
  const sym = `bitmap_icon_skull_loading_${i}`;
  check(iconH.includes(`const unsigned char ${sym} []`),
    `icon.h must define ${sym} (the boot loader animation)`);
}
{
  const start = iconH.indexOf("const unsigned char bitmap_icon_skull_loading_1 []");
  const body = iconH.slice(start, iconH.indexOf("};", start));
  const bytes = body.match(/0x[0-9A-Fa-f]{2}/g) || [];
  const need = Math.ceil(100 / 8) * 120;
  check(bytes.length >= need,
    `skull_loading_1 holds ${bytes.length} bytes, ${need} needed for 100x120`);
}

/* —— the boot text the firmware actually prints —— */

// decodeObfTo() XORs; tftPrintObf defaults to key = k0(). OBF_PN must come out
// as "ESP32-DIV" and OBF_DN as "CiferTech" under one key, or the boot screen
// in the preview would name something the device does not.
{
  const vals = (name) => {
    const m = sharedH.match(new RegExp(`static const uint8_t ${name}\\[\\]\\s*=\\s*\\{([^}]*)\\}`));
    check(!!m, `${name} must exist in shared.h`);
    return [...m[1].matchAll(/\d+/g)].map((x) => Number(x[0]));
  };
  const pn = vals("OBF_PN");
  const dn = vals("OBF_DN");
  const keys = [];
  for (let k = 0; k < 256; k++) {
    if (String.fromCharCode(...pn.map((v) => v ^ k)) === "ESP32-DIV") keys.push(k);
  }
  check(keys.length === 1, `OBF_PN should decode under exactly one key, got ${keys.length}`);
  const k = keys[0];
  check(String.fromCharCode(...dn.map((v) => v ^ k)) === "CiferTech",
    "OBF_DN must decode to CiferTech under the same key as OBF_PN");
  check(utilsCpp.includes("in[i] ^ key"), "decodeObfTo must be a plain XOR");
}

// The version printed at boot is the firmware's own macro, not a literal.
{
  check(/ESP32DIV_VERSION\s+"[^"]+"/.test(sharedH), "shared.h must define ESP32DIV_VERSION");
  check(renderer.includes("ESP32DIV_VERSION"),
    "the renderer must read the version from the firmware, not hardcode it");
}

/* —— the renderer must decode, not impersonate —— */

for (const fn of ["_bitmap_from_icon_h", "bitmap_icon_cifer", "bitmap_icon_skull_loading_1"]) {
  check(renderer.includes(fn), `renderer must use ${fn}`);
}
check(renderer.includes("ICON_H"), "renderer must read ESP32-DIV/icon.h");

// The invented symbols must be gone. If one reappears, a frame is showing
// artwork the device never draws.
for (const glyph of ["≈", "⚙", "⌘", "▤", "≋", "▦"]) {
  check(!renderer.includes(`"${glyph}"`), `renderer must not draw the invented glyph ${glyph}`);
}
check(!renderer.includes("GLYPHS"), "the GLYPHS stand-in table must not come back");

/* —— every image the README embeds must be a file the renderer writes ——
 *
 * Not just the first one. The README shows boot/menu thumbnails before the
 * contact sheet, and taking match[1] silently asserted against a thumbnail
 * -- a check that only held because of which image happened to come first.
 */
{
  const embedded = [...readme.matchAll(/!\[[^\]]*\]\((docs\/images\/([^)]+))\)/g)]
    .map((m) => m[2]);
  check(embedded.length > 0, "README must embed at least one docs/images/*.png preview");

  const written = new Set([...renderer.matchAll(/"([\w.-]+\.png)"/g)].map((m) => m[1]));
  // The numbered frames are written from the `frames` list, not a literal.
  for (const m of renderer.matchAll(/\(\u0022(\d\d-[a-z0-9-]+)\u0022/g)) written.add(`${m[1]}.png`);

  for (const img of embedded) {
    check(written.has(img),
      `README embeds ${img}, which the renderer never writes (it writes ${[...written].join(", ")})`);
  }
}

console.log(`OK: ${checks} checks passed (preview artwork)`);
