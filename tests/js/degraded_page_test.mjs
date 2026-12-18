/* Degraded page: build.json is unreachable but the image is served.
 *
 * Kept in its own file because docs/main.js is an ES module, and a second
 * import in the same process does not re-execute it. A degraded page has to
 * start from a clean module registry, which means a clean process.
 */
import assert from "node:assert";

const ROOT = new URL("../../docs/", import.meta.url).href;
let checks = 0;
function check(ok, msg) {
  assert.ok(ok, msg);
  checks++;
}

/* —— Degraded page: no build.json, image present ——
 *
 * The version is unknown here, so the label cannot name the build. But the
 * image is served, so the page must offer it and must NOT claim it is
 * missing. This is the case that broke when the tagged upstream files were
 * deleted: the probe hit a file that no longer exists and the page concluded
 * the site had no image, while serving one. */
{
  const nodes = new Map();
  const mk = (tag) => ({
    tagName: tag, dataset: {}, style: { removeProperty() {}, setProperty() {} },
    hidden: true, textContent: "", attributes: {}, listeners: {},
    classList: { add() {}, remove() {}, toggle() {}, contains: () => false },
    setAttribute(k, v) { this.attributes[k] = v; }, removeAttribute(k) { delete this.attributes[k]; },
    getAttribute(k) { return this.attributes[k] ?? null; },
    addEventListener(t, f) { (this.listeners[t] ||= []).push(f); },
    querySelector() { return null; }, querySelectorAll() { return []; },
    appendChild() {}, remove() {}, focus() {},
  });
  const byId = (id) => { if (!nodes.has(id)) nodes.set(id, mk(id)); return nodes.get(id); };
  const board = mk("button");
  board.dataset = { board: "v2", chip: "ESP32-S3", size: "1.7 MB", esptool: "esp32s3" };
  const picker = mk("div");
  picker.querySelector = () => board; picker.querySelectorAll = () => [board];

  const saved = { document: globalThis.document, window: globalThis.window,
    fetch: globalThis.fetch, FirmwareSource: globalThis.FirmwareSource };
  const define = (k, v) => Object.defineProperty(globalThis, k, { value: v, configurable: true, writable: true });

  define("document", {
    getElementById: (id) => (id === "board-picker" ? picker : byId(id)),
    querySelector: () => null, querySelectorAll: () => [], createElement: mk,
  });
  define("window", {
    location: { hostname: "deoviron3d.github.io", pathname: "/ESP32-DIV/", protocol: "https:",
      href: "https://deoviron3d.github.io/ESP32-DIV/" },
    addEventListener() {}, innerWidth: 1280,
  });
  define("navigator", { serial: {} });
  define("requestAnimationFrame", () => {});
  globalThis.URL.createObjectURL = () => "blob:test";
  globalThis.URL.revokeObjectURL = () => {};

  const served = [];
  define("fetch", async (url) => {
    const u = String(url);
    if (u.includes("build.json")) return new Response("gone", { status: 404 });
    if (u.includes("releases/latest")) return new Response(JSON.stringify({
      tag_name: "v1.7.2",
      assets: [{ name: "ESP32-DIV-v2-v1.7.2.bin", browser_download_url: "https://example/v2.bin" }],
    }), { status: 200 });
    if (u.startsWith("firmware/")) { served.push(u); return new Response(null, { status: 200 }); }
    if (u.includes("api.github.com")) {
      return new Response(JSON.stringify({ stargazers_count: 0, forks_count: 0 }), { status: 200 });
    }
    return new Response("{}", { status: 404 });
  });

  const cfgMod = await import(`${ROOT}fork-config.js`);
  define("ForkConfig", cfgMod.default ?? saved.ForkConfig);
  define("window", Object.assign(globalThis.window, { ForkConfig: globalThis.ForkConfig }));
  const mod = await import(`${ROOT}firmware-source.js`);
  define("FirmwareSource", mod.default ?? saved.FirmwareSource);
  await import(`${ROOT}main.js`);
  await new Promise((r) => setTimeout(r, 400));

  check(byId("fw-stale-warn").hidden === true,
    "no build.json but image served: must not claim the image is missing");
  check(byId("install-btn").style.display === "",
    "no build.json but image served: install button must be offered");
  check(byId("dl-btn").href === "firmware/esp32-div-v2-merged.bin",
    `must probe the file that exists, got ${byId("dl-btn").href}`);
  check(served.every((u) => !u.includes("ESP32-DIV-v2-v1.7.2-merged")),
    `must never probe a deleted tagged file, probed ${JSON.stringify([...new Set(served)])}`);

  for (const [k, v] of Object.entries(saved)) if (v !== undefined) define(k, v);
}
console.log(`OK: ${checks} checks passed (degraded page)`);
