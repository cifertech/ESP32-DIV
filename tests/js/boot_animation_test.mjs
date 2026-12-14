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
check(layer.children.length > 1, 'menu not reached after boot');
console.log('V2 boot preview: 20 firmware bitmap frames, logo and timing passed');
