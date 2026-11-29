# ESP32Authenticator

Hardware authenticator built on the **XTEINK X4 Pro Pocket eReader** (ESP32-S3).
Second board in progress: **Seeed reTerminal Sticky** (ESP32-S3, board class
`devices/boards/sticky.h`, [hardware-sticky.md](docs/hardware-sticky.md)).
Firmware: C/C++ on **ESP-IDF**.

## Overview

- Stores encrypted credential files (`vault.bin`, `fido.bin`); settings in
  `config.json`.
- Credential entry: site (name) / login / password / TOTP / FIDO2.
- Credentials are shown on the e-ink screen and sent to the host via:
  - **BLE keyboard** (HID): types login/password/TOTP code;
  - **FIDO2 / U2F** authenticator over BLE and USB HID.

## Status

- Not yet: eFuse-bound key; the sync of another seed phrase's stores (only
  shown on Server > Sync).

## Architecture

All docs: [docs/README.md](docs/README.md).

Functions and status: [architecture.md](docs/architecture.md#functionality); X4 Pro
screen design: [x4-design.md](docs/x4-design.md).

Stack (ESP-IDF, BLE, Wi-Fi, web), config, tests, flash layout: [architecture.md](docs/architecture.md).
Wi-Fi and the web site are ported from approver-esp32 (see [sources.md](docs/sources.md)).

User manual with screenshots: [manual/README.md](docs/manual/README.md).

## Build

ESP-IDF setup, build/flash, tests, web site access, CLI: [build.md](docs/build.md).

Windows 11 BLE FIDO2 fix (GATT tail service): [windows-ble-fido.md](docs/windows-ble-fido.md).

LionKey fork (CTAP 2.2/2.3 features, EdDSA, U2F): [lionkey-update-plan.md](docs/lionkey-update-plan.md).

Credential store encryption, PSRAM store, SD for hundreds of keys (analysis): [storage-encryption.md](docs/storage-encryption.md).

Store file format (header, key, vault/fido payloads, writes): [storage-format.md](docs/storage-format.md).

Testing on the board (console, screen screenshots and made-up touches,
`config test`, the FIDO2 suite): [testing-on-device.md](docs/testing-on-device.md).

## Hardware

Pinout, display controllers, devices: [hardware.md](docs/hardware.md).
USB-locked X4 Pro (flashing via CrossPoint): [hardware-locked.md](docs/hardware-locked.md).
reTerminal Sticky (pinout, devices, porting): [hardware-sticky.md](docs/hardware-sticky.md).

## Sources

Reference projects (local paths + git): [sources.md](docs/sources.md).

## Rules

- All docs and code comments are in English.
- Docs are as compact as possible.
- Commit directly to `main` and push right after committing.
- Commits and MRs: append ` +ai` to the subject/title; no `Co-Authored-By` or similar trailers.
- Release (when the user asks): a lightweight tag, the next `x.y.z` after the
  latest (`git tag --sort=-creatordate`), on the last pushed commit of `main`;
  `git push origin <tag>` runs the release workflow ([build.md](docs/build.md)).
  Auto mode may block the tag push: then leave it to the user (`! git push
  origin <tag>`). Then `idf.py reconfigure` so builds carry the tag.
- Reply in the language of the request.
- Decisions live in pure headers (`<cstdint>`/`<cstddef>` only) with host tests;
  hardware code only carries them out. Run `host_test\run.cmd` after changes
  (`host_test\lionkey.cmd` after changes in `lib/lionkey`).
- Nothing over ~1 KB on a task stack (main 3.5 KB, console/httpd 4 KB): use the
  heap or static storage (a stack copy of the config boot-looped the board).
  Large static buffers take `EXT_RAM_BSS_ATTR` (PSRAM, zero-initialised only);
  a stack goes there only if its task never touches the flash.
- Passwords never in logs, console dumps or HTTP answers; the web write path is
  a whitelist; config changes from the site are memory-only until saved.
- Verify on the board after flashing (console via `utils/`, HTTP via `curl`).
- The board holds the user's real data (FIDO2 credentials, PIN, BLE bonds,
  Wi-Fi passwords): `fido2 reset`, deleting non-test credentials, `ble unpair`,
  `spiffs format` only when the user asks. Test leftovers (`ctap-test*.example`)
  may be removed.
