/* Resolve which firmware file the flasher should offer for a board.
 *
 * Two situations exist, and the page cannot tell them apart by looking at
 * itself, so a deployment states which one it is:
 *
 *   * A site built by this repository's own workflow ships a
 *     `firmware/build.json` naming the commit its images were built from.
 *     Those images are `esp32-div-<board>-merged.bin` (the names the
 *     packaging job produces) and they are the only ones the page may offer,
 *     because the clone they belong to is not upstream.
 *
 *   * The upstream site ships no build.json: the flasher falls back to the
 *     release-tag scheme (`ESP32-DIV-<board>-v<version>-merged.bin`), which
 *     is also how the bundles baked into docs/firmware are named, and how
 *     releases are uploaded.
 *
 * This is a plain script, not a module, so that index.html can load it ahead
 * of main.js. It is deliberately free of DOM access so tests can execute it
 * under Node (tests/js/firmware_source_test.mjs).
 */
(function (root) {
  "use strict";

  var PREFIX = { v2: "ESP32-DIV-v2", v1: "ESP32-DIV-v1", cyd: "ESP32-DIV-cyd" };
  var CHIP = { v2: "ESP32-S3", v1: "ESP32", cyd: "ESP32" };

  /* A version label is shown as-is when it already looks like a tag; a bare
   * number gets a leading v. Build versions look like "v1.7.2-dev.abc1234". */
  function versionLabel(version) {
    if (!version) return "dev";
    return /^v/i.test(version) ? version : "v" + version;
  }

  function shortCommit(commit) {
    return String(commit || "").slice(0, 7);
  }

  /* Parse a build.json payload. Returns null when it is not a local build,
   * so callers can fall back rather than offer a file that is not there. */
  function parseBuild(data, fallbackVersion) {
    if (!data || typeof data !== "object") return null;
    if (typeof data.commit !== "string" || !/^[0-9a-f]{7,40}$/i.test(data.commit)) {
      return null;
    }
    var version = data.version
      ? String(data.version)
      : versionLabel(fallbackVersion) + "-dev." + shortCommit(data.commit);
    return {
      version: version,
      commit: data.commit,
      short: shortCommit(data.commit),
      built: data.built || null,
    };
  }

  /* Resolve one board's firmware. Always returns an object; only the fields
   * that apply to the chosen mode are populated.
   *
   *   mode        "local" (build.json known), "fallback" (unknown version,
   *               packaging names)
   *   version     label for the build
   *   fileName    name under firmware/
   *   binPath     site-relative path to fetch
   *   cacheBust   query value, so a rebuild is not served from cache
   *   releaseName name of the matching GitHub release asset, if any
   */
  function resolveBoard(board, options) {
    options = options || {};
    var local = options.localBuild || null;
    var upstreamVersion = options.upstreamVersion || "1.7.2";
    var prefix = PREFIX[board];
    if (!prefix) throw new Error("unknown board: " + board);

    if (local) {
      var name = "esp32-div-" + board + "-merged.bin";
      return {
        mode: "local",
        version: local.version,
        fileName: name,
        binPath: "firmware/" + name,
        cacheBust: local.commit,
        releaseName: null,
      };
    }

    /* No build.json: the version is unknown, but the files this repository
     * serves are still the packaging names -- the release-tagged names were
     * upstream's and no longer exist here. Probing the packaging name is the
     * only probe that can succeed; probing the old name reported "not on this
     * site" for an image the site was in fact serving.
     *
     * releaseName is kept so a page with no image at all can still offer the
     * release asset instead of a dead link. */
    var name = "esp32-div-" + board + "-merged.bin";
    return {
      mode: "fallback",
      version: upstreamVersion,
      fileName: name,
      binPath: "firmware/" + name,
      cacheBust: upstreamVersion,
      releaseName: prefix + "-v" + upstreamVersion + ".bin",
    };
  }

  /* The ESP Web Tools manifest handed to <esp-web-install-button>. The image
   * is a merged one, so it starts at offset 0 and needs no second part. */
  function manifestFor(board, source, manifestName, pageHref) {
    var url = new URL(source.binPath, pageHref);
    url.searchParams.set("cb", source.cacheBust);
    return {
      name: manifestName || prefixName(board),
      version: source.version.replace(/^v/i, ""),
      new_install_prompt_erase: true,
      builds: [
        {
          chipFamily: CHIP[board],
          parts: [{ path: url.href, offset: 0 }],
        },
      ],
    };
  }

  function prefixName(board) {
    return { v2: "ESP32-DIV v2", v1: "ESP32-DIV v1", cyd: "ESP32-DIV CYD" }[board] || board;
  }

  var api = {
    resolveBoard: resolveBoard,
    parseBuild: parseBuild,
    versionLabel: versionLabel,
    manifestFor: manifestFor,
    prefixName: prefixName,
    CHIP: CHIP,
  };

  if (typeof module === "object" && module.exports) module.exports = api;
  root.FirmwareSource = api;
})(typeof window !== "undefined" ? window : globalThis);
