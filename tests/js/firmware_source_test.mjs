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

/* —— resolveBoard: without a build, behaviour is the old one —— */
{
  for (const board of ["v2", "v1", "cyd"]) {
    const s = FS.resolveBoard(board, { localBuild: null, upstreamVersion: "1.7.2" });
    const prefix = { v2: "ESP32-DIV-v2", v1: "ESP32-DIV-v1", cyd: "ESP32-DIV-cyd" }[board];
    check(s.mode === "upstream", `${board}: upstream mode with no build`);
    check(s.fileName === `${prefix}-v1.7.2-merged.bin`, `${board}: release-tag name preserved`);
    check(s.releaseName === `${prefix}-v1.7.2.bin`, `${board}: release asset name preserved`);
  }
}

/* —— a release version is echoed, so a newer tag is picked up —— */
{
  const s = FS.resolveBoard("v2", { localBuild: null, upstreamVersion: "1.8.0" });
  check(s.fileName === "ESP32-DIV-v2-v1.8.0-merged.bin", "tracks the release version");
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

  // Upstream manifests use the same builder, so the two modes cannot drift.
  const up = FS.manifestFor("cyd", FS.resolveBoard("cyd", { localBuild: null, upstreamVersion: "1.7.2" }), null, PAGE);
  check(up.name === "ESP32-DIV CYD", "default name when none is given");
  check(new URL(up.builds[0].parts[0].path).pathname ===
    "/ESP32-DIV/firmware/ESP32-DIV-cyd-v1.7.2-merged.bin", "upstream path unchanged");
}

console.log(`OK: ${checks} checks passed (firmware source resolution)`);
