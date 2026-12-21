/* Verifies web/device-preview.html:
 *   1. it is up to date with web/device/ sources (web/build-preview.py --check),
 *   2. both inline <script> blocks parse,
 *   3. the page executes against a minimal DOM shim and reaches the main menu.
 *
 * This is a syntax/behaviour smoke test, not a visual check.
 *
 * Run: node tests/js/single_file_preview_test.mjs
 */

import { execFileSync } from 'node:child_process';
import fs from 'node:fs';
import path from 'node:path';
import { fileURLToPath } from 'node:url';

const here = path.dirname(fileURLToPath(import.meta.url));
const repo = path.resolve(here, '../..');
const preview = path.join(repo, 'web/device-preview.html');
const builder = path.join(repo, 'web/build-preview.py');

let failures = 0;
function check(ok, label) {
  if (!ok) {
    failures += 1;
    console.error(`FAIL: ${label}`);
  }
}

// 1. Freshness.
try {
  execFileSync('python3', [builder, '--check'], { stdio: 'pipe' });
  check(true, 'preview is fresh');
} catch (error) {
  check(false, `preview is stale: ${error.stdout?.toString().trim() || error.message}`);
}

const html = fs.readFileSync(preview, 'utf8');
const blocks = [...html.matchAll(/<script>([\s\S]*?)<\/script>/g)].map((m) => m[1]);
/* The point of this file is that nothing is fetched: every script must be
 * inline. The count is not the invariant -- it grew from two to three when
 * the live WiFi dashboard was inlined -- so assert that no external script
 * is referenced, and that at least the data and app blocks exist. */
check(blocks.length >= 2, `at least two inline script blocks, got ${blocks.length}`);
check(!/<script[^>]+src=/i.test(html), 'no external script tags: the preview must open from file://');
check(!/\bimport\s+[\w{*]/.test(html), 'no ES-module imports survive the build');

// 2. Parse each block.
for (const [index, source] of blocks.entries()) {
  const file = path.join('/tmp', `spectra_preview_block_${index}.js`);
  fs.writeFileSync(file, source);
  try {
    execFileSync('node', ['--check', file], { stdio: 'pipe' });
    check(true, `block ${index} parses`);
  } catch {
    check(false, `block ${index} does not parse`);
  }
}

// 3. Execute against a DOM shim.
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
}

const nodes = new Map();
const byId = (id) => {
  if (!nodes.has(id)) nodes.set(id, new ShimNode('div'));
  return nodes.get(id);
};
const docListeners = {};

globalThis.window = globalThis;
globalThis.document = {
  getElementById: byId,
  createElement: (tag) => new ShimNode(tag),
  createDocumentFragment: () => new ShimNode('fragment'),
  createTextNode: (text) => {
    const n = new ShimNode('#text');
    n._text = text;
    return n;
  },
  addEventListener: (type, fn) => { (docListeners[type] ||= []).push(fn); },
};
// Run timers immediately so the boot sequence completes.
globalThis.setTimeout = (fn) => { fn(); return 1; };
globalThis.clearTimeout = () => {};

let threw = null;
try {
  for (const source of blocks) new Function(source)();
} catch (error) {
  threw = error;
}
check(threw === null, `preview executes without throwing${threw ? `: ${threw.message}` : ''}`);
check((docListeners.keydown || []).length === 1, 'keyboard handler registered');

// Navigation must not throw at any point.
for (const key of ['ArrowDown', 'ArrowDown', 'Enter', 'Escape', 'Tab', 'ArrowUp']) {
  try {
    for (const fn of docListeners.keydown || []) fn({ key, preventDefault() {} });
  } catch (error) {
    check(false, `key "${key}" threw: ${error.message}`);
  }
}
check(byId('screen-layer').children.length > 0, 'screen has rendered content');

console.log(failures === 0 ? 'single-file preview: all checks passed' : `${failures} failure(s)`);
process.exit(failures === 0 ? 0 : 1);
