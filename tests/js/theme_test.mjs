/* The device palette must stay navy-on-black, and must stay consistent.
 *
 * Two bugs this pins, both of which shipped happily because nothing checked:
 *
 * 1. shared.h defined UI_ACCENT to a literal, and later `#ifndef UI_ACCENT`
 *    meant the palette system never got to set it. applyThemeToPalette() and
 *    the Settings accent picker were therefore dead for that field.
 * 2. SettingsStore.h had ACCENT_PRESET_COUNT = 7 while kAccentPresets had 8
 *    entries after Navy was added. accentPresetClamp() would never index the
 *    last one, and the count is used as a modulus when cycling, so a preset
 *    was silently unreachable.
 *
 * Colours are checked by converting RGB565 back to sRGB and asserting the hue
 * lands in blue territory. A hex literal that looks navy in source can be
 * cyan on the panel -- 0x2EDF is cyan -- so checking the digits is not enough.
 */
import { readFileSync } from "node:fs";

const ROOT = new URL("../../", import.meta.url);
const read = (p) => readFileSync(new URL(p, ROOT), "utf8");

let checks = 0;
function check(ok, msg) {
  if (!ok) throw new Error(msg);
  checks++;
}

const sharedH = read("ESP32-DIV/shared.h");
const settingsH = read("ESP32-DIV/SettingsStore.h");
const settingsCpp = read("ESP32-DIV/SettingsStore.cpp");
const themeCpp = read("ESP32-DIV/Theme.cpp");

/* —— RGB565 round trip, the same arithmetic the panel applies —— */
function to565(r, g, b) {
  return ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
}
function from565(v) {
  const r = (v >> 11) & 0x1f, g = (v >> 5) & 0x3f, b = v & 0x1f;
  return [Math.round((r * 255) / 31), Math.round((g * 255) / 63), Math.round((b * 255) / 31)];
}
const hex = (name) => {
  const m = sharedH.match(new RegExp(`#define\\s+${name}\\s+0x([0-9A-Fa-f]{4})`));
  check(!!m, `shared.h must define ${name} as a 0xRRRR literal`);
  return parseInt(m[1], 16);
};

/* —— the ground is black-ish and the accent is blue, measured not eyeballed —— */
{
  const [r, g, b] = from565(hex("BG_Dark"));
  check(r <= 24 && g <= 24 && b <= 40, `BG_Dark must read near-black, got rgb(${r},${g},${b})`);
  check(b >= r, `BG_Dark must lean blue, got rgb(${r},${g},${b})`);
}
{
  const [r, g, b] = from565(hex("ICON_Dark"));
  check(b > 150, `accent must be a bright blue, got rgb(${r},${g},${b})`);
  check(b > g + 60, `accent must not drift cyan (g too high): rgb(${r},${g},${b})`);
  check(b > r + 100, `accent must not drift purple (r too high): rgb(${r},${g},${b})`);
}
{
  // Panels and hairlines sit between the ground and the accent, not above it.
  const bg = from565(hex("BG_Dark"))[2];
  const fg = from565(hex("FG_Dark"))[2];
  const line = from565(hex("LINE_Dark"))[2];
  const icon = from565(hex("ICON_Dark"))[2];
  check(bg < fg && fg < line && line < icon,
    `luminance must climb bg < panel < line < accent, got ${bg} ${fg} ${line} ${icon}`);
}

/* —— the accent field is driven by the palette, not frozen by a literal —— */
{
  // The guarded definition must be the only one, so UI.accent wins.
  const defs = [...sharedH.matchAll(/^#define\s+UI_ACCENT\b.*$/gm)].map((m) => m[0]);
  check(defs.length === 1, `UI_ACCENT must be defined once, found ${defs.length}: ${defs.join(" | ")}`);
  check(defs[0].includes("UI.accent"),
    `UI_ACCENT must resolve to UI.accent so the theme drives it, got "${defs[0]}"`);

  // The initial palette must not carry a stale amber, or the first paint is
  // the wrong colour until applyThemeToPalette() runs.
  const init = themeCpp.match(/UiPalette UI = \{([^}]*)\}/);
  check(!!init, "Theme.cpp must initialise UiPalette");
  check(!/0x3166|0xFBE4/i.test(init[1]),
    `the initial palette must not hardcode the old charcoal/amber, got ${init[1].trim()}`);
}

/* —— the preset count must match the table, or a preset is unreachable —— */
{
  const count = Number(settingsH.match(/ACCENT_PRESET_COUNT\s*=\s*(\d+)/)[1]);
  const table = settingsCpp.slice(settingsCpp.indexOf("kAccentPresets"));
  const body = table.slice(0, table.indexOf("};"));
  const entries = [...body.matchAll(/\{\s*"([^"]+)"\s*,\s*(?:0x)?([0-9A-Fa-f]{4})\s*\}/g)]
    .map((m) => ({ name: m[1], value: m[2] }));
  check(entries.length === count,
    `ACCENT_PRESET_COUNT is ${count} but kAccentPresets has ${entries.length} entries`);

  // Index 0 is the default a fresh device uses.
  const first = entries[0];
  check(first.name === "Navy", `preset 0 must be Navy, got ${first.name}`);
  const [r, g, b] = from565(parseInt(first.value, 16));
  check(b > g && b > r, `preset 0 must be blue, got "${first.name}" rgb(${r},${g},${b})`);

  // Every preset must be a value the panel can actually produce.
  for (const e of entries) {
    const v = parseInt(e.value, 16);
    check(v >= 0 && v <= 0xffff, `"${e.name}" must be a 16-bit RGB565 value`);
  }
}

/* —— the light theme must not still be amber —— */
{
  const m = sharedH.match(/#define\s+ICON_Light\s+0x([0-9A-Fa-f]{4})/);
  check(!!m, "shared.h must define ICON_Light");
  check(m[1].toUpperCase() !== "FBE4", "ICON_Light must not stay amber");
}

console.log(`OK: ${checks} checks passed (navy theme)`);
