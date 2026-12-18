/* The one place a clone says which repository it is.
 *
 * docs/main.js, the flasher tool and the generated pages all read this, so
 * repointing a fork is a single edit. fork.json at the repository root is the
 * source; this file is the browser's copy of it, and tests/js/fork_config_test.mjs
 * fails if the two disagree — a fork that edits only one would half-move.
 *
 * Loaded before main.js, as a plain script, like firmware-source.js.
 */
(function (root) {
  "use strict";

  var CONFIG = {
    owner: "deoviron3d",
    repo: "ESP32-DIV",
    branch: "main",
    site: "https://deoviron3d.github.io/ESP32-DIV/",
    upstream: { owner: "cifertech", repo: "ESP32-DIV" },
  };

  CONFIG.slug = CONFIG.owner + "/" + CONFIG.repo;
  CONFIG.upstreamSlug = CONFIG.upstream.owner + "/" + CONFIG.upstream.repo;
  CONFIG.repoUrl = "https://github.com/" + CONFIG.slug;
  CONFIG.apiUrl = "https://api.github.com/repos/" + CONFIG.slug;
  CONFIG.releasesUrl = CONFIG.repoUrl + "/releases";
  CONFIG.wikiUrl = CONFIG.repoUrl + "/wiki";
  CONFIG.issuesUrl = CONFIG.repoUrl + "/issues";
  CONFIG.discussionsUrl = CONFIG.repoUrl + "/discussions";

  /* Attribution is not optional: MIT requires the copyright notice, and a
   * reader deserves to know what this derives from. */
  CONFIG.upstreamUrl = "https://github.com/" + CONFIG.upstreamSlug;

  if (typeof module === "object" && module.exports) module.exports = CONFIG;
  root.ForkConfig = CONFIG;
})(typeof window !== "undefined" ? window : globalThis);
