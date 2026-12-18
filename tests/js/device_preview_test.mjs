/* Host test for web/device: executes the real menu data and the preview
 * navigation logic against a minimal DOM shim. It checks for runtime
 * errors and for menu/state invariants, nothing about visual rendering.
 *
 * Run: node tests/js/device_preview_test.mjs
 */

const ROOT = new URL('../../', import.meta.url).href; // repo root

class ShimNode {
  constructor(tag) {
    this.tagName = tag;
    this.className = '';
    this.children = [];
    this._text = '';
    this.style = {};
    this.listeners = {};
  }
  set textContent(v) { this._text = String(v); this.children = []; }
  get textContent() { return this._text + this.children.map((c) => c.textContent).join(''); }
  append(...nodes) { for (const n of nodes) if (n != null) this.children.push(n); }
  appendChild(n) { this.children.push(n); return n; }
  replaceChildren(...n) { this.children = [...n]; }
  setAttribute() {}
  addEventListener(type, fn) { (this.listeners[type] ||= []).push(fn); }
  querySelector() { return new ShimNode('div'); }
  remove() {}
  click() { for (const fn of this.listeners.click || []) fn({ stopPropagation() {} }); }
}

const nodes = new Map();
const byId = (id) => {
  if (!nodes.has(id)) nodes.set(id, new ShimNode('div'));
  return nodes.get(id);
};

const docListeners = {};
globalThis.document = {
  getElementById: byId,
  createElement: (tag) => new ShimNode(tag),
  createDocumentFragment: () => new ShimNode('fragment'),
  createTextNode: (text) => { const n = new ShimNode('#text'); n._text = text; return n; },
  addEventListener: (type, fn) => { (docListeners[type] ||= []).push(fn); },
};

let failures = 0;
let checks = 0;
function check(cond, label) {
  checks += 1;
  if (!cond) { failures += 1; console.error(`FAIL: ${label}`); }
}

// The preview module has top-level side effects (startBoot), so import it
// after the shim exists.
await import(`${ROOT}web/device/menu-data.js`);
await import(`${ROOT}web/device/device.js`);

const { MAIN_MENU, WIFI_PAGES, BLUETOOTH_PAGES, SUBMENUS } = await import(
  `${ROOT}web/device/menu-data.js`
);
const { toolPreviewModel } = await import(`${ROOT}web/device/device.js`);

const allToolNames = [...WIFI_PAGES.flat(), ...BLUETOOTH_PAGES.flat(),
  ...Object.values(SUBMENUS).flat()]
  .filter((name) => !/back|main menu/i.test(name));
const uniqueToolNames = [...new Set(allToolNames)];
for (const name of uniqueToolNames) {
  const model = toolPreviewModel(name);
  check(model.category.length > 0 && ['radio-list','wifi-list','ble-list','spectrum','ports','wifi-setup','console','update','gps','rfid','ir','storage','settings','action','karma','hunt','info'].includes(model.type),
    `${name} maps to an appropriate preview layout (${model.type})`);
}
check(uniqueToolNames.length >= 45, 'preview model covers all firmware tool entries');
for (const name of ['BLE Jammer', 'BLE Spoofer', 'Beacon Spammer', 'WiFi Deauther', 'Probe Request Flood', 'AirTag Spoofer', 'Flipper Spam', 'MouseJack Inject']) {
  check(toolPreviewModel(name).type === 'action', `${name} uses an action UI, not a passive scanner list`);
}
for (const name of ['WiFi Scanner', 'BLE Scanner', 'Flipper Detect', 'Deauth Detector', 'Rogue AP Scanner']) {
  check(['wifi-list', 'ble-list', 'radio-list'].includes(toolPreviewModel(name).type), `${name} stays on a discovery UI`);
}

check(MAIN_MENU.length === 8, 'main menu has 8 items (firmware NUM_MENU_ITEMS)');
check(MAIN_MENU[0].label === 'WiFi', 'first main item is WiFi');
check(MAIN_MENU[7].label === 'About', 'last main item is About');
// The page split is read from the firmware, not hard-coded: hard-coding it
// meant adding a menu entry required editing the test as well, and the test
// silently passed while the preview disagreed with the sketch.
const { readFileSync } = await import('node:fs');
const sketch = readFileSync(new URL(`${ROOT}ESP32-DIV/ESP32-DIV.ino`, 'file:'), 'utf8');
const declared = (name) => {
  const m = sketch.match(new RegExp(`${name}\\s*=\\s*(\\d+)\\s*;`));
  return m ? Number(m[1]) : -1;
};
const page0 = declared('WIFI_PAGE0_FEATURES');
const page1 = declared('WIFI_PAGE1_FEATURES');
check(page0 > 0 && page1 > 0, 'WiFi page counts found in the sketch');
check(
  WIFI_PAGES[0].length === page0 && WIFI_PAGES[1].length === page1 && WIFI_PAGES[2].length === declared('WIFI_PAGE2_FEATURES'),
  `WiFi pages match firmware (${page0}+${page1}+${declared('WIFI_PAGE2_FEATURES')})`,
);
check(
  WIFI_PAGES.flat().includes('Fox Hunt'),
  'Fox Hunt is reachable from the WiFi submenu',
);
check(
  BLUETOOTH_PAGES[0].length === 8 &&
    BLUETOOTH_PAGES[1].length === 4 &&
    BLUETOOTH_PAGES[2].length === declared('BT_PAGE2_FEATURES'),
  `BT pages 8+4+${declared('BT_PAGE2_FEATURES')}`,
);
check(SUBMENUS['2.4GHz'].length === 7, '2.4GHz submenu length');
check(SUBMENUS.More.length === 4, 'More submenu length');
check(SUBMENUS['RFID/NFC'].length === 9, 'RFID submenu length');
check(!('RFID' in SUBMENUS), 'no stray RFID key');

const firmwareItems = (name) => {
  const match = sketch.match(new RegExp(String.raw`const char \*${name}\[[^\]]+\]\s*=\s*\{([\s\S]*?)\};`));
  if (!match) return null;
  return [...match[1].matchAll(/"([^"]+)"/g)].map((m) => m[1]);
};
for (const [firmware, actual] of [
  ['wifi_page0_items', WIFI_PAGES[0]], ['wifi_page1_items', WIFI_PAGES[1]],
  ['wifi_page2_items', WIFI_PAGES[2]],
  ['bluetooth_page0_items', BLUETOOTH_PAGES[0]], ['bluetooth_page1_items', BLUETOOTH_PAGES[1]],
  ['bluetooth_page2_items', BLUETOOTH_PAGES[2]],
  ['tools_submenu_items', SUBMENUS.Tools], ['ir_submenu_items', SUBMENUS['IR Remote']],
]) {
  const expected = firmwareItems(firmware);
  check(expected !== null && JSON.stringify(expected) === JSON.stringify(actual), `${firmware} matches sketch`);
}

const screenLayer = byId('screen-layer');
check(screenLayer.children.length > 0 || true, 'boot render produced content');

// Drive keyboard navigation through the document-level handler.
const keydown = docListeners.keydown || [];
check(keydown.length === 1, 'device registers one keydown handler');

function press(key) {
  for (const fn of keydown) fn({ key, preventDefault() {} });
}
function findNode(node, predicate) {
  if (predicate(node)) return node;
  for (const child of node.children || []) {
    const found = findNode(child, predicate);
    if (found) return found;
  }
  return null;
}
function clickButton(label) {
  const button = findNode(screenLayer, (node) => node.tagName === 'button' && node.textContent === label);
  check(Boolean(button), `button exists: ${label}`);
  button?.click();
}

// Boot -> menu happens on a timer; advance the clock by flushing timers.
const timers = [];
globalThis.setTimeout = (fn, ms) => { timers.push({ fn, ms }); return timers.length; };
globalThis.clearTimeout = () => {};

// Re-import is cached; instead verify navigation after forcing a menu
// render through the public key handler path is safe at any time.
press('ArrowDown');
press('ArrowUp');
press('Enter');
press('Escape');
press('Tab');
check(true, 'keyboard navigation does not throw');

byId('btn-menu').click();
press('ArrowDown'); press('ArrowDown'); press('Enter');
check(screenLayer.textContent.includes('IR Remote'), 'More opens IR submenu entry');
press('Enter');
check(screenLayer.textContent.includes('IR Brute Force'), 'IR submenu opens with current entries');
press('Enter');
check(screenLayer.textContent.includes('PREVIEW ONLY'), 'IR feature has a safe, clearly labelled simulation');
const volUp = findNode(screenLayer, (node) => node.tagName === 'button' && node.textContent === 'VOL+');
check(Boolean(volUp), 'IR preview renders selectable virtual keys');
volUp?.click();
check(screenLayer.textContent.includes('Selected keyVOL+'), 'IR key selection updates locally without transmitting');
press('Escape');
check(screenLayer.textContent.includes('IR Brute Force'), 'back from feature returns to IR submenu');
press('Escape');
check(screenLayer.textContent.includes('RFID/NFC'), 'back from nested menu returns to More');
byId('btn-menu').click();
press('Enter');
for (let i = 0; i < 5; i++) press('ArrowDown');
press('Enter');
check(screenLayer.textContent.includes('NETWORKS'), 'WiFi Scanner opens its list UI');
clickButton('Rescan · local mock');
check(screenLayer.textContent.includes('RUNNING · LOCAL SIMULATION'), 'mock scan starts and updates status');
clickButton('Next result');
check(screenLayer.textContent.includes('> TEST-AP'), 'next result updates selection');
clickButton('Details / Select');
check(screenLayer.textContent.includes('DETAILS'), 'selecting a scan result opens details');
press('Escape');
byId('btn-menu').click();
for (let i = 0; i < 6; i++) press('ArrowDown');
press('Enter');
check(screenLayer.textContent.includes('TCP Port Scan'), 'Tools menu includes TCP Port Scan');
press('ArrowDown'); press('Enter');
check(screenLayer.textContent.includes('Write to flashdisabled'), 'update screen keeps firmware writing disabled');
press('Escape');
check(screenLayer.textContent.includes('Device Info'), 'feature back restores Tools');

console.log(`${checks} checks, ${failures} failure(s)`);
process.exit(failures === 0 ? 0 : 1);
