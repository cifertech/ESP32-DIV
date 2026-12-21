# SomloK — upstream reference package

This folder records the SomloK ESP32-DIV V2 project as an upstream reference. It is kept separate from the main ESP32-DIV firmware and is **not integrated into the build**.

## Upstream

- Repository: https://github.com/MaliosDark/ESP32-DIV-SOMLOK
- Project: SomloK
- Version identified in the supplied archive: `v1.0.0-somlok`
- Upstream commit checked: `0298ebc5400c0eb838b5166acdd3720f588680a9` (2026-07-06)

## What was in the supplied ZIP

The archive included:
- Project documentation and a 93-entry tool catalog.
- An ESP32-S3 precompiled firmware image and bootloader/partition binaries.
- An SD-card resource archive and companion animation/media files.
- A separate HTML web flasher and local flasher server.

## Import scope

The supplied ZIP **did not contain the firmware source** (`.ino`, `.cpp`, `.c`, or `.h`). The firmware folder contained only precompiled binaries, metadata, and documentation. Its firmware README also refers to a build script that was not present in the ZIP.

For that reason, this folder imports the project attribution, license, disclaimer, and security notice as reference material only. It does not claim that SomloK's firmware has been ported, merged, compiled, or tested in this repository.

The precompiled firmware, SD-card archive, media files, and separate flasher were not copied into the production firmware or installer. This repository already has its own multi-board build and web-installer workflow; substituting an ESP32-S3-only image or a second flasher would risk confusing the supported V1, V2, and CYD paths.

## Before any future port

1. Obtain the actual SomloK source files and confirm that their licensing and attribution remain intact.
2. Review hardware pin assignments, libraries, partitions, and board-revision detection against this repository.
3. Port individual compatible modules into isolated changes.
4. Run the existing host tests and all applicable firmware builds.
5. Verify behavior on the actual target board before describing any feature as supported.

## Legal and safety notices

The upstream license and full upstream disclaimer are preserved in this folder. Read `LICENSE` and `DISCLAIMER.md` before using or redistributing any SomloK-derived material. The upstream project describes RF and wireless research capabilities; use must remain within applicable law and explicitly authorized environments.
