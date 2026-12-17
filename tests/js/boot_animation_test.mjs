/* Boot preview uses the firmware bitmaps and the same nominal frame timing. */
import { BOOT_ART } from '../../web/device/boot-art.js';
class Node {
  constructor(tag) { this.tagName = tag; this.children = []; this.listeners = {}; this.style = {}; this.textContent = ''; }
  append(...nodes) { this.children.push(...nodes); }
  replaceChildren(...nodes) { this.children = nodes; }
  setAttribute() {}
  addEventListener(type, fn) { this.listeners[type] = fn; }
}
const nodes = new Map();
const get = (id) => { if (!nodes.has(id)) nodes.set(id, new Node('div')); return nodes.get(id); };
globalThis.document = {
  getElementById: get, createElement: (tag) => new Node(tag),
  createDocumentFragment: () => new Node('fragment'),
  createTextNode: (text) => { const n = new Node('#text'); n.textContent = text; return n; },
  addEventListener() {},
};
const timers = [];
globalThis.setTimeout = (fn, ms) => { timers.push({ fn, ms }); return timers.length; };
globalThis.clearTimeout = () => {};
await import('../../web/device/device.js');
const layer = get('screen-layer');
function check(condition, msg) { if (!condition) throw new Error(msg); }
function image() { return layer.children[0].children[0]; }
for (let i = 0; i < 20; i++) {
  check(image().src === BOOT_ART.loading[i % 10], `incorrect frame ${i}`);
  const timer = timers.shift();
  check(timer && timer.ms === 100, `incorrect frame duration ${i}`);
  timer.fn();
}
check(image().src === BOOT_ART.logo, 'logo bitmap missing');
check(layer.children[0].children.some((n) => n.textContent === BOOT_ART.version), 'firmware version missing');
const timer = timers.shift();
check(timer && timer.ms === 500, 'logo duration differs from setup()');
timer.fn();
const card = layer.children[0].children[0];
const labels = card.children.map((node) => node.textContent);
check(labels.includes('RECENT UPDATES'), 'preview update title missing');
check(labels.some((text) => text.includes('Safer submenu navigation')), 'navigation fix missing');
check(labels.some((text) => text.includes('Image layout validation')), 'flash validation update missing');
check(labels.some((text) => text.includes('not shown on device boot')), 'preview-only note missing');
const updateTimer = timers.shift();
check(updateTimer && updateTimer.ms === 2200, 'update card duration missing');
updateTimer.fn();
check(layer.children.length > 1, 'menu not reached after preview update card');

// Restart in manual mode and step through every boot stage without timers.
get('btn-boot-mode').listeners.click();
check(get('boot-step-label').textContent.includes('step 1/22'), 'manual mode did not restart at first boot frame');
check(timers.length === 0, 'manual mode unexpectedly scheduled an automatic step');
for (let i = 1; i < 22; i++) get('btn-boot-next').listeners.click();
check(get('boot-step-label').textContent.includes('Recent updates'), 'manual stepping did not reach final update stage');
check(layer.children[0].children[0].children.some((n) => n.textContent.includes('Image layout validation')), 'manual mode update card missing');
get('btn-boot-next').listeners.click();
check(layer.children.length > 1, 'manual finish did not enter the menu');
console.log('V2 boot preview: timed sequence and every manual boot step passed');
