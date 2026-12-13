/* Host test for docs/firmware-source.js, the module that decides which
 * firmware file the flasher offers.
 *
 * The rule that matters: a site built by this repository's own workflow must
 * offer the images built from this repository's commits, never upstream's
 * release-tagged files, and must say which commit that was. The upstream site
 * has no build.json, and must keep working exactly as before.
 *
 * Run: node tests/js/firmware_source_test.mjs
 */

const { default: assert } = await import("node:assert/strict");
const ROOT = new URL("../../", import.meta.url).href;

await import(`${ROOT}docs/firmware-source.js`);
const FS = globalThis.FirmwareSource;

let checks = 0;
function check(cond, label) {
  checks += 1;
  assert.ok(cond, label);
}

const PAGE = "https://deoviron3d.github.io/ESP32-DIV/";

/* —— parseBuild: only a real commit makes a build "local" —— */
{
  const build = FS.parseBuild(
    { version: "v1.7.2-dev.abc1234", commit: "abc1234def5678", base_version: "v1.7.2" },
    "1.7.2"
  );
  check(build && build.version === "v1.7.2-dev.abc1234", "keeps the label the workflow wrote");
  check(build.short === "abc1234", "exposes the short commit");

  check(FS.parseBuild(null, "1.7.2") === null, "null payload is not a build");
  check(FS.parseBuild({}, "1.7.2") === null, "empty object is not a build");
  check(FS.parseBuild({ commit: "nope" }, "1.7.2") === null, "non-hex commit rejected");
  check(FS.parseBuild({ commit: "" }, "1.7.2") === null, "empty commit rejected");

  // A build.json with no version still yields one carrying the commit, so a
  // reader can always see what is being flashed.
  const bare = FS.parseBuild({ commit: "deadbeef" }, "1.7.2");
  check(bare.version === "v1.7.2-dev.deadbee", `derived label, got ${bare.version}`);
}

/* —— resolveBoard: local build wins over the release-tag scheme —— */
{
  const local = FS.parseBuild({ version: "v1.7.2-dev.abc1234", commit: "abc1234" }, "1.7.2");

  for (const board of ["v2", "v1", "cyd"]) {
    const s = FS.resolveBoard(board, { localBuild: local, upstreamVersion: "1.7.2" });
    check(s.mode === "local", `${board}: local mode when a build exists`);
    check(s.fileName === `esp32-div-${board}-merged.bin`, `${board}: uses the packaging name, got ${s.fileName}`);
    check(s.binPath === `firmware/esp32-div-${board}-merged.bin`, `${board}: path under firmware/`);
    check(s.releaseName === null, `${board}: no release asset is claimed`);
    check(s.cacheBust === "abc1234", `${board}: cache-busted by commit`);
    check(!s.fileName.includes("v1.7.2"), `${board}: must not claim the upstream release name`);
  }
}

/* —— resolveBoard: without a build, the packaging name is still what is served ——
 *
 * Regression: the release-tagged names (`ESP32-DIV-v2-v1.7.2-merged.bin`) were
 * upstream's. This fork serves only the packaging names and deleted the tagged
 * files. A degraded page (build.json unreachable) probed the tagged name, got a
 * 404 from a file that no longer exists, and told the reader the image "isn't
 * on this site yet" while the site was serving it under another name.
 */
{
  for (const board of ["v2", "v1", "cyd"]) {
    const s = FS.resolveBoard(board, { localBuild: null, upstreamVersion: "1.7.2" });
    const prefix = { v2: "ESP32-DIV-v2", v1: "ESP32-DIV-v1", cyd: "ESP32-DIV-cyd" }[board];
    check(s.mode === "fallback", `${board}: fallback mode with no build`);
    check(s.fileName === `esp32-div-${board}-merged.bin`,
      `${board}: must probe a file that exists, got ${s.fileName}`);
    check(!s.fileName.includes("v1.7.2"), `${board}: must not probe the deleted tagged name`);
    check(s.releaseName === `${prefix}-v1.7.2.bin`, `${board}: release asset still offered as a fallback`);
  }
}

/* —— the release version still drives the fallback asset name —— */
{
  const s = FS.resolveBoard("v2", { localBuild: null, upstreamVersion: "1.8.0" });
  check(s.releaseName === "ESP32-DIV-v2-v1.8.0.bin", "release asset tracks the release version");
  check(s.binPath === "firmware/esp32-div-v2-merged.bin", "site path is version-independent");
}

{
  check((() => { try { FS.resolveBoard("nope", {}); return false; } catch { return true; } })(),
    "unknown board throws rather than resolving to a wrong file");
}

/* —— manifestFor: the shape ESP Web Tools needs —— */
{
  const local = FS.parseBuild({ version: "v1.7.2-dev.abc1234", commit: "abc1234" }, "1.7.2");
  const s = FS.resolveBoard("v2", { localBuild: local });
  const m = FS.manifestFor("v2", s, "ESP32-DIV v2", PAGE);

  check(m.chipFamily === undefined, "no stray top-level chipFamily");
  check(m.new_install_prompt_erase === true, "erases the chip so every part is written");
  check(m.version === "1.7.2-dev.abc1234", "manifest version is un-prefixed like releases");
  check(m.builds.length === 1, "one build");
  check(m.builds[0].chipFamily === "ESP32-S3", "v2 is ESP32-S3");
  check(m.builds[0].parts.length === 1, "single merged part");
  check(m.builds[0].parts[0].offset === 0, "merged image flashes at offset 0");

  const url = new URL(m.builds[0].parts[0].path);
  check(url.origin === "https://deoviron3d.github.io", `stays on the serving origin, got ${url.origin}`);
  check(url.pathname === "/ESP32-DIV/firmware/esp32-div-v2-merged.bin", `correct path, got ${url.pathname}`);
  check(url.searchParams.get("cb") === "abc1234", "cache-bust present");

  const v1 = FS.manifestFor("v1", FS.resolveBoard("v1", { localBuild: local }), "ESP32-DIV v1", PAGE);
  check(v1.builds[0].chipFamily === "ESP32", "v1 is ESP32");

  // Both modes use the same builder, so their manifests cannot drift.
  const up = FS.manifestFor("cyd", FS.resolveBoard("cyd", { localBuild: null, upstreamVersion: "1.7.2" }), null, PAGE);
  check(up.name === "ESP32-DIV CYD", "default name when none is given");
  check(new URL(up.builds[0].parts[0].path).pathname ===
    "/ESP32-DIV/firmware/esp32-div-cyd-merged.bin", "fallback manifest points at a real file");
}


/* —— Regression: two bugs seen on the live site, 2026-12-13 ——
 *
 * 1. A locally built image was declared "isn't on this site yet" because the
 *    warning's visibility ignored the mode. The install button was hidden on
 *    a site whose image was present.
 * 2. Every version label still read "v1.7.2" (the release fallback) while the
 *    page served "v1.7.2-dev.54de8b3". The label named firmware that was not
 *    being served.
 *
 * These are behavioural, so they run docs/main.js against a DOM shim rather
 * than testing the resolver alone.
 */
{
  const nodes = new Map();
  const mk = (tag) => ({
    tagName: tag, dataset: {}, style: { removeProperty() {}, setProperty() {} },
    hidden: true, textContent: "", attributes: {}, listeners: {},
    classList: { add() {}, remove() {}, toggle() {}, contains: () => false },
    setAttribute(k, v) { this.attributes[k] = v; },
    removeAttribute(k) { delete this.attributes[k]; },
    getAttribute(k) { return this.attributes[k] ?? null; },
    addEventListener(t, f) { (this.listeners[t] ||= []).push(f); },
    querySelector() { return null; }, querySelectorAll() { return []; },
    appendChild() {}, remove() {}, focus() {},
  });
  const byId = (id) => { if (!nodes.has(id)) nodes.set(id, mk(id)); return nodes.get(id); };
  /* Record every write to the warning's hidden flag. Asserting only on the
   * final value would miss a stale write that a later correct one repairs,
   * and would miss the reverse: the false warning the live site showed. */
  const hiddenWrites = [];
  Object.defineProperty(byId("fw-stale-warn"), "hidden", {
    get() { return this._h ?? true; },
    set(v) { hiddenWrites.push(v); this._h = v; },
  });
  const board = mk("button");
  board.dataset = { board: "v2", chip: "ESP32-S3", size: "1.7 MB", esptool: "esp32s3" };
  const picker = mk("div");
  picker.querySelector = () => board;
  picker.querySelectorAll = () => [board];
  const versionEls = [mk("span"), mk("span"), mk("span")];

  const saved = {
    document: globalThis.document, window: globalThis.window,
    fetch: globalThis.fetch, FirmwareSource: globalThis.FirmwareSource,
  };
  const define = (k, v) => Object.defineProperty(globalThis, k, { value: v, configurable: true, writable: true });

  define("document", {
    getElementById: (id) => (id === "board-picker" ? picker : byId(id)),
    querySelector: () => null,
    querySelectorAll: (sel) => (sel === "[data-repo-version]" ? versionEls : []),
    createElement: mk,
  });
  define("window", {
    location: {
      hostname: "deoviron3d.github.io", pathname: "/ESP32-DIV/", protocol: "https:",
      href: "https://deoviron3d.github.io/ESP32-DIV/",
    },
    addEventListener() {}, innerWidth: 1280,
  });
  define("navigator", { serial: {} });
  define("requestAnimationFrame", () => {});
  globalThis.URL.createObjectURL = () => "blob:test";
  globalThis.URL.revokeObjectURL = () => {};

  const BUILD = { version: "v1.7.2-dev.54de8b3", commit: "54de8b38b1bc2fc703fe161f4155a4b5cf433561" };
  /* The first check runs before build.json is known, so the version is
   * unknown; it must still probe a file that exists. Resolve that FIRST call
   * slowly and as a 404 to model the window this fork actually creates: the
   * image is present, but at load nobody has told the page so.
   *
   * Without both guards -- the sequence check and withholding the warning
   * until the build state is known -- this 404 paints "isn't on this site
   * yet" on a site that serves the image. That is the bug the live site had,
   * and the reason the fetch below answers in that order. */
  /* Ordering matters and must be deterministic, not a race that happens to
   * land one way on a fast machine. The page's FIRST check is the stale one;
   * it must answer 404 (image not at the resolved path) and must answer
   * AFTER the good check that follows build.json. So the first one is slow
   * and the second is immediate -- the reverse of what a naive simulation
   * does, and the order that hid the bug when this test first ran. */
  let firmwareChecks = 0;
  define("fetch", async (url) => {
    const u = String(url);
    if (u.includes("build.json")) return new Response(JSON.stringify(BUILD), { status: 200 });
    if (u.startsWith("firmware/")) {
      const n = ++firmwareChecks;
      if (n === 1) {
        await new Promise((r) => setTimeout(r, 200));
        return new Response(null, { status: 404 });
      }
      return new Response(null, { status: 200 });
    }
    if (u.includes("api.github.com")) {
      return new Response(JSON.stringify({ stargazers_count: 0, forks_count: 0 }), { status: 200 });
    }
    return new Response("{}", { status: 404 });
  });

  const cfgMod = await import(`${ROOT}docs/fork-config.js`);
  define("ForkConfig", cfgMod.default ?? saved.ForkConfig);
  define("window", Object.assign(globalThis.window, { ForkConfig: globalThis.ForkConfig }));
  const mod = await import(`${ROOT}docs/firmware-source.js`);
  define("FirmwareSource", mod.default ?? saved.FirmwareSource);
  await import(`${ROOT}docs/main.js`);
  /* The stale check deliberately answers after 120 ms. Waiting less than
   * that means the bug never gets a chance to write and the test passes
   * without the fix -- which is exactly how the first version of this test
   * lied. Wait past the slowest branch, including the 2.5 s build.json
   * timeout used on a real site. */
  await new Promise((r) => setTimeout(r, 400));

  check(byId("fw-stale-warn").hidden === true,
    "a present local image must not be reported as missing");
  check(!hiddenWrites.includes(false),
    `a stale check must never flash the "not on this site" warning, writes were ${JSON.stringify(hiddenWrites)}`);
  check(byId("install-btn").style.display === "",
    "the install button must be visible when the image is present");
  check(byId("dl-btn").href === "firmware/esp32-div-v2-merged.bin",
    `download must point at the local image, got ${byId("dl-btn").href}`);
  check(versionEls.every((el) => el.textContent === "v1.7.2-dev.54de8b3"),
    `version labels must name the build served, got ${versionEls.map((e) => e.textContent)}`);

  for (const [k, v] of Object.entries(saved)) if (v !== undefined) define(k, v);
}


console.log(`OK: ${checks} checks passed (firmware source resolution)`);
