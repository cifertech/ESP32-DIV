/* The fork's identity lives in two files: fork.json (read by Python tools and
 * this test) and docs/fork-config.js (read by the browser). They must agree.
 *
 * A fork that edits only one half-moves the repository: the site would claim
 * one repository while the flasher downloaded from another. That is the exact
 * class of bug this whole change exists to remove, so it is checked rather
 * than assumed.
 *
 * Run: node tests/js/fork_config_test.mjs
 */

import assert from "node:assert/strict";
import { readFileSync } from "node:fs";

const ROOT = new URL("../../", import.meta.url).href;
const json = JSON.parse(readFileSync(new URL("fork.json", ROOT), "utf8"));
await import(`${ROOT}docs/fork-config.js`);
const js = globalThis.ForkConfig;

let checks = 0;
function check(cond, label) {
  checks += 1;
  assert.ok(cond, label);
}

check(json.owner && json.repo, "fork.json names an owner and repo");
check(js.owner === json.owner && js.repo === json.repo,
  `fork.json says ${json.owner}/${json.repo}, fork-config.js says ${js.owner}/${js.repo}`);
check(js.upstream.owner === json.upstream.owner && js.upstream.repo === json.upstream.repo,
  "upstream attribution agrees between the two files");
check(js.branch === json.branch, "branch agrees");

/* The derived URLs must be built from the configured repository, not baked in:
 * if any of these does not contain the configured slug, a literal survived. */
const slug = `${json.owner}/${json.repo}`;
for (const key of ["repoUrl", "apiUrl", "releasesUrl", "wikiUrl", "issuesUrl", "discussionsUrl"]) {
  check(String(js[key]).includes(slug), `${key} points at ${slug}, got ${js[key]}`);
}
check(js.apiUrl === `https://api.github.com/repos/${slug}`, "api url shape");
check(js.upstreamUrl.includes(`${json.upstream.owner}/${json.upstream.repo}`),
  "upstream attribution url names the upstream project");

/* No page or script may carry a hardcoded repository URL any more. The
 * firmware/source-check tools are excluded: they read the *upstream* issue
 * tracker on purpose. */
const files = [
  "docs/index.html", "docs/main.js", "docs/firmware-source.js",
  "docs/fork-config.js", "docs/project-viewer.js",
];
const upstreamSlug = `${json.upstream.owner}/${json.upstream.repo}`;

/* The one permitted upstream URL is the attribution link in the page footer:
 * MIT requires the notice and the reader deserves the lineage. Any other
 * hardcoded upstream URL is a leftover from the pre-fork sweep. */
for (const f of files) {
  const text = readFileSync(new URL(f, ROOT), "utf8");
  const hits = [...text.matchAll(new RegExp(`github\\.com/${upstreamSlug.replace("/", "\\/")}`, "g"))];
  if (f === "docs/index.html") {
    check(hits.length === 1, `index.html should mention upstream exactly once (attribution), found ${hits.length}`);
  } else {
    check(hits.length === 0, `${f} must not hardcode github.com/${upstreamSlug} (found ${hits.length})`);
  }
}

/* index.html must route its repository links through data attributes, or the
 * rewrite in main.js silently skips them. */
const html = readFileSync(new URL("docs/index.html", ROOT), "utf8");
check(/<script src="fork-config\.js"><\/script>/.test(html),
  "index.html loads fork-config.js");
check(html.indexOf("fork-config.js") < html.indexOf("main.js"),
  "fork-config.js loads before main.js");
/* A static fallback href is right: if main.js never runs, a dead "#" link is
 * worse than a generic repository link. What must not happen is a data
 * attribute with no fallback, or a hardcoded upstream URL. */
const dead = [...html.matchAll(/(data-repo-link="[a-z]+"|data-wiki-page="[^"]*")\s+href="#"/g)];
check(dead.length === 0, `every routed link needs a static fallback, found ${JSON.stringify(dead.map((m) => m[0]))}`);
check(/data-repo-link="upstream"/.test(html), "attribution link to the upstream project is present");
check(/MIT © CiferTech/.test(html), "the original copyright line survives");

console.log(`OK: ${checks} checks passed (fork configuration)`);
