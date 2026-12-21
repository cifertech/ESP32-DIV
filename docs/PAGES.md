# Publishing this site to GitHub Pages

The site in `docs/` publishes to:

    https://<owner>.github.io/<repo>/

which for this repository is **https://deoviron3d.github.io/ESP32-DIV/**. The
address is fixed by GitHub: a project site is served from the account that owns
the repository.

Which repository the page describes is set in [`fork.json`](../fork.json) and
its browser copy [`docs/fork-config.js`](../docs/fork-config.js). Changing
`owner`/`repo` there repoints every link, API call and download; the two files
are kept in agreement by `tests/js/fork_config_test.mjs`.

## One manual step (not optional)

**Settings → Pages → Source: GitHub Actions.**

Creating a Pages site is an admin-only API call: a workflow token is refused
(`403 Resource not accessible by integration`), so no workflow in this
repository can do it for you. `actions/configure-pages` has an
`enablement: true` option, but its action.yml requires a token other than
`GITHUB_TOKEN` (a PAT with Pages write, or an App with
`administration:write`), so it is deliberately not used.

`pages-deploy.yml` therefore checks `GET /repos/{owner}/{repo}/pages` before
building anything and fails in seconds with the instruction above, instead of
compiling for half an hour and then 404ing at deploy time.

## What the workflow does

`.github/workflows/pages-deploy.yml` builds, stages and publishes:

1. Compiles the sketch for V2, V1 and CYD with the pinned toolchain, using the
   same matrix as `compile-firmware.yml`.
2. Merges each profile into one image and writes it to
   `docs/firmware/esp32-div-<board>-merged.bin`, replacing the checked-in
   upstream binaries.
3. Verifies the images (bootloader magic at the chip's real offset, application
   image at `0x10000`, plausible size) before anything is published.
4. Writes `docs/firmware/build.json` naming the commit it built from.
5. Checks `index.html` and `build.json` agree with the files on disk.
6. Uploads `docs/` as the Pages artifact and deploys it.

It runs on pushes to `main` that touch `docs/`, `ESP32-DIV/` or `Libraries/`,
and on demand from the Actions tab.

## Why the page was changed

Two behaviours would have served the wrong firmware from a clone:

- `main.js` names images by release tag
  (`firmware/ESP32-DIV-v2-v1.7.2-merged.bin`) and read the version from
  **upstream's** `api.github.com/repos/cifertech/ESP32-DIV/releases/latest`.
  Published unchanged, a clone's flasher would have offered upstream's old
  binaries under upstream's version number.
- `docs/firmware/` contained upstream's binaries, and the compile workflow
  produces differently-named files (`esp32-div-v2-merged.bin`), so a staged
  build would have sat next to files the page never referenced. Those binaries
  have been deleted; the folder now holds only what the deploy produces.

Both are fixed:

- `docs/firmware-source.js` (tested by `tests/js/firmware_source_test.mjs`
  and `tests/js/degraded_page_test.mjs`) resolves the image per board. When
  `firmware/build.json` is present the page offers
  `esp32-div-<board>-merged.bin`, labelled with the commit. When it is not,
  the version is unknown but the path is the same one — the release-tagged
  names were upstream's and no longer exist here, so probing them reported
  "not on this site" for an image the site was serving.
- `main.js` takes the repository it describes from `docs/fork-config.js`,
  which mirrors `fork.json`. Nothing is inferred from the hostname.
- A visible badge (`this clone · v1.7.2-dev.<sha>`) appears on this fork's
  site, so its flashing page cannot be mistaken for the official one.

The checked-in `manifest*.json` files are standalone ESP Web Tools fallbacks
pinned to the latest published release assets. They must use the exact release
asset names (the V2 image is `ESP32-DIV-v2-v1.7.2.bin`, not a source-tree
`*-merged.bin` path). The dynamically generated manifest from `main.js` is
preferred on the deployed site because it targets the freshly built Pages
image for that deployment's commit.

## Local preview

    python3 -m http.server -d docs 8000

Web Serial requires a secure context. `localhost` counts, but the flasher only
shows images that exist; to preview the flashing path, place images in
`docs/firmware/` under the names `esp32-div-<board>-merged.bin`.

## What this does not do

- It does not flash a board. The images are compile-verified, not
  hardware-verified; see `docs/V2-VALIDATION.md`.
- It does not create releases itself. `release-firmware.yml` runs after this
  workflow succeeds and publishes the same verified images as release assets;
  "Download .bin" works either way because it points at the staged image.
- It does not publish anywhere but `https://<owner>.github.io/ESP32-DIV/`.
