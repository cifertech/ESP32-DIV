#!/usr/bin/env python3
"""Generate an ESP Web Tools installer for SPECTRA / ESP32-DIV.

ESP Web Tools flashes an ESP32 straight from Chrome or Edge over Web Serial,
given a manifest that names the image and its flash offset. This tool writes
those manifests and a small page around them, so the firmware can be installed
without installing Arduino, PlatformIO or esptool.

The page works two ways:

  * Opened from disk (file://) it still renders and explains how to use the
    downloaded images, but Web Serial needs a secure context, so the install
    button is inactive. This is stated rather than hidden.
  * Served over HTTPS or from localhost it flashes directly.

`--verify` checks the output as a set: every manifest referenced by the page
exists, every image referenced by a manifest exists, and no manifest points at
a path that escapes the bundle.

Usage:
    python3 tools/make_web_installer.py --out dist
    python3 tools/make_web_installer.py --verify dist
    python3 tools/make_web_installer.py --self-test

Exit codes: 0 = ok, 1 = problems found.
"""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

# Board profiles, matching the compile-firmware.yml matrix.
PROFILES = [
    {
        "id": "v2",
        "name": "ESP32-DIV V2",
        "chip": "ESP32-S3",
        "note": "ESP32-S3 · custom PCB · 16 MB flash",
    },
    {
        "id": "v1",
        "name": "ESP32-DIV V1",
        "chip": "ESP32",
        "note": "classic ESP32 · custom PCB · 16 MB flash",
    },
    {
        "id": "cyd",
        "name": "CYD",
        "chip": "ESP32",
        "note": "classic ESP32 · Cheap Yellow Display · 16 MB flash",
    },
]

ESP_WEB_TOOLS_CDN = "https://unpkg.com/esp-web-tools@10/dist/web/install-button.js?module"


def manifest_for(profile: dict, version: str) -> dict:
    """One ESP Web Tools manifest.

    The merged image starts at offset 0 and contains the bootloader, the
    partition table and the application, so a blank chip is written completely
    in one pass.
    """
    return {
        "name": profile["name"],
        "version": version,
        "new_install_prompt_erase": True,
        "builds": [
            {
                "chipFamily": profile["chip"],
                "parts": [
                    {
                        "path": f"esp32-div-{profile['id']}-merged.bin",
                        "offset": 0,
                    }
                ],
            }
        ],
    }


def render_page(version: str) -> str:
    cards = []
    for p in PROFILES:
        cards.append(
            f"""      <article class="card">
        <h3>{p['name']}</h3>
        <p class="note">{p['note']}</p>
        <esp-web-install-button manifest="manifest-{p['id']}.json">
          <button slot="activate" class="btn">Install firmware</button>
          <span slot="unsupported">This browser has no Web Serial. Use Chrome or
            Edge on desktop, then reload this page.</span>
          <span slot="not-allowed">Web Serial needs HTTPS or localhost. Serve this
            folder over `python3 -m http.server` and open it there.</span>
        </esp-web-install-button>
        <p class="dl"><a href="esp32-div-{p['id']}-merged.bin" download>Download .bin</a></p>
      </article>"""
        )

    return f"""<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>SPECTRA / ESP32-DIV — browser flasher</title>
<script type="module" src="{ESP_WEB_TOOLS_CDN}"></script>
<style>
  :root {{ color-scheme: dark; }}
  body {{ margin: 0 auto; max-width: 46rem; padding: 2rem 1.25rem 4rem;
         font: 16px/1.55 system-ui, -apple-system, Segoe UI, sans-serif;
         background: #12151a; color: #e6e9ef; }}
  h1 {{ font-size: 1.6rem; margin: 0 0 .25rem; }}
  .ver {{ color: #8b96a8; margin: 0 0 2rem; }}
  .card {{ border: 1px solid #262c36; border-radius: 12px; padding: 1.1rem 1.25rem;
           margin: 0 0 1rem; background: #171b21; }}
  .card h3 {{ margin: 0 0 .2rem; font-size: 1.05rem; }}
  .note {{ color: #8b96a8; font-size: .9rem; margin: 0 0 .9rem; }}
  .btn {{ background: #2f7fed; color: #fff; border: 0; border-radius: 8px;
          padding: .6rem 1.1rem; font-size: .95rem; font-weight: 600; cursor: pointer; }}
  .btn:hover {{ background: #4a91f5; }}
  .dl {{ margin: .8rem 0 0; font-size: .88rem; }}
  a {{ color: #6fb1ff; }}
  .warn {{ border-left: 3px solid #d9a13b; background: #1d1a13; padding: .8rem 1rem;
           border-radius: 6px; margin: 0 0 1.75rem; font-size: .92rem; }}
  details {{ margin-top: 2rem; color: #a9b3c2; font-size: .9rem; }}
  code {{ background: #0c0f13; padding: .15rem .4rem; border-radius: 4px; }}
</style>
</head>
<body>
  <h1>SPECTRA / ESP32-DIV</h1>
  <p class="ver">Firmware {version} — flash from your browser, nothing to install.</p>

  <div class="warn">
    <strong>Web Serial needs Chrome or Edge on desktop, served over HTTPS or
    localhost.</strong> Opening this file directly from disk will show this page
    but leave the install button inactive. Either serve the folder
    (<code>python3 -m http.server</code>) or use the <code>.bin</code> links with
    esptool.
  </div>

{chr(10).join(cards)}

  <details>
    <summary>Flashing with esptool instead</summary>
    <p>Each <code>.bin</code> above is a complete image starting at offset 0 —
       bootloader, partition table and application. For V2 (ESP32-S3):</p>
    <p><code>esptool.py --chip esp32s3 --baud 921600 write_flash 0x0 esp32-div-v2-merged.bin</code></p>
    <p>For V1 and CYD use <code>--chip esp32</code> and the matching file.</p>
    <p>If the board is not detected, hold <strong>BOOT</strong>, tap
       <strong>RESET</strong>, release BOOT, then retry. Use a data-capable USB
       cable, not a charge-only one.</p>
  </details>

  <details>
    <summary>What this does not do</summary>
    <p>This flashes firmware only. It cannot verify that the radios, display or
       touch panel work on your board, and it does not calibrate the touch
       panel — run <strong>Settings → Touch Calibrate</strong> after first
       boot.</p>
  </details>
</body>
</html>
"""


def write_bundle(out: Path, version: str) -> list[Path]:
    out.mkdir(parents=True, exist_ok=True)
    written = []
    for p in PROFILES:
        path = out / f"manifest-{p['id']}.json"
        path.write_text(json.dumps(manifest_for(p, version), indent=2) + "\n")
        written.append(path)
    page = out / "index.html"
    page.write_text(render_page(version))
    written.append(page)
    return written


def verify(out: Path, require_images: bool = True) -> list[str]:
    """Check the bundle is self-consistent and does not escape itself.

    `require_images=False` checks only the manifests, page and path safety, for
    a dry run where the .bin files have not been produced yet.
    """
    errors = []
    if not out.is_dir():
        return [f"{out} is not a directory"]

    index = out / "index.html"
    if not index.exists():
        errors.append("index.html missing")
        return errors

    html = index.read_text()

    # Every manifest the page references must exist, and be referenced.
    referenced = set()
    for p in PROFILES:
        name = f"manifest-{p['id']}.json"
        if name not in html:
            errors.append(f"{name}: page does not reference this manifest")
        referenced.add(name)
        mpath = out / name
        if not mpath.exists():
            errors.append(f"{name}: missing")
            continue

        try:
            manifest = json.loads(mpath.read_text())
        except json.JSONDecodeError as exc:
            errors.append(f"{name}: invalid JSON ({exc})")
            continue

        if manifest.get("new_install_prompt_erase") is not True:
            errors.append(
                f"{name}: new_install_prompt_erase should be true so a blank "
                f"chip is fully written"
            )

        for build in manifest.get("builds", []):
            if build.get("chipFamily") not in ("ESP32", "ESP32-S3"):
                errors.append(
                    f"{name}: unexpected chipFamily {build.get('chipFamily')!r}"
                )
            for part in build.get("parts", []):
                rel = part.get("path", "")
                # A path that climbs out of the bundle would flash the wrong
                # file or 404 at install time.
                if ".." in Path(rel).parts or rel.startswith("/"):
                    errors.append(f"{name}: part path escapes the bundle: {rel}")
                    continue
                if require_images and not (out / rel).exists():
                    errors.append(f"{name}: image missing: {rel}")
                if part.get("offset") != 0:
                    errors.append(
                        f"{name}: {rel} should be at offset 0 (merged image)"
                    )

    # Stray manifests mean the page and the files have drifted apart.
    for path in out.glob("manifest-*.json"):
        if path.name not in referenced:
            errors.append(f"{path.name}: present but not referenced by index.html")

    return errors


def self_test() -> int:
    """Prove verify() fails on a broken bundle."""
    import tempfile

    failures = []
    def make_images(d: Path) -> None:
        """Stand-in images, so verify() tests structure rather than disk state."""
        for p in PROFILES:
            (d / f"esp32-div-{p['id']}-merged.bin").write_bytes(b"\xE9" + b"\x00" * 63)

    with tempfile.TemporaryDirectory() as tmp:
        out = Path(tmp)
        write_bundle(out, "test")
        make_images(out)
        errors = verify(out)
        if errors:
            failures.append(f"verify() rejected a complete bundle: {errors}")

        # 0. A manifest whose offset is not 0 must be rejected.
        m0 = out / "manifest-v2.json"
        d0 = json.loads(m0.read_text())
        d0["builds"][0]["parts"][0]["offset"] = 0x1000
        m0.write_text(json.dumps(d0))
        if not any("offset 0" in e for e in verify(out)):
            failures.append("did not flag a non-zero offset")
        write_bundle(out, "test")

        # 1. Remove an image the manifest points at.
        (out / "esp32-div-v2-merged.bin").unlink(missing_ok=True)
        if not any("image missing" in e for e in verify(out)):
            failures.append("did not flag a missing image")

        # 2. Point a part outside the bundle.
        write_bundle(out, "test")
        m = out / "manifest-v1.json"
        d = json.loads(m.read_text())
        d["builds"][0]["parts"][0]["path"] = "../evil.bin"
        m.write_text(json.dumps(d))
        if not any("escapes the bundle" in e for e in verify(out)):
            failures.append("did not flag a path escaping the bundle")

        # 3. Leave an unreferenced manifest.
        write_bundle(out, "test")
        make_images(out)
        (out / "manifest-extra.json").write_text("{}")
        if not any("not referenced" in e for e in verify(out)):
            failures.append("did not flag a stray manifest")

    if failures:
        print("SELF-TEST FAILED:", file=sys.stderr)
        for f in failures:
            print("  " + f, file=sys.stderr)
        return 1
    print("OK: self-test passed")
    return 0


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out", type=Path, help="output directory")
    parser.add_argument("--parts", type=Path, help="directory of compiled parts")
    parser.add_argument("--version", default="dev", help="version string")
    parser.add_argument("--verify", type=Path, help="verify an existing bundle")
    parser.add_argument("--self-test", action="store_true")
    args = parser.parse_args(argv)

    if args.self_test:
        return self_test()

    if args.verify:
        errors = verify(args.verify)
        if errors:
            print(f"FAIL: {len(errors)} problem(s) in {args.verify}", file=sys.stderr)
            for e in errors:
                print("  " + e, file=sys.stderr)
            return 1
        print(f"OK: {args.verify} is a consistent installer bundle")
        return 0

    if not args.out:
        parser.error("--out is required unless --verify or --self-test is used")

    version = args.version
    # Prefer the version embedded in the sketch when available.
    cfg = ROOT / "ESP32-DIV" / "shared.h"
    if version == "dev" and cfg.exists():
        import re

        m = re.search(r'#define\s+FirmwareVersion\s+"([^"]+)"', cfg.read_text())
        if m:
            version = m.group(1)

    written = write_bundle(args.out, version)
    print(f"wrote {len(written)} files to {args.out} (version {version})")

    # Images are produced by the packaging job, not by this tool, so they are
    # only required by --verify, which runs after they exist.
    errors = verify(args.out, require_images=False)
    if errors:
        print(f"FAIL: {len(errors)} problem(s)", file=sys.stderr)
        for e in errors:
            print("  " + e, file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
