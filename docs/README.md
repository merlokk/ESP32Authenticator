# Docs

Paths in backticks (`components/…`, `utils/`, `../crosspoint-reader`) are
relative to the repository root.

| Doc | What |
|---|---|
| [manual/README.md](manual/README.md) | User manual with screenshots |
| [architecture.md](architecture.md) | Functions and status, stack (ESP-IDF, BLE, Wi-Fi, web), config, tests, flash layout |
| [x4-design.md](x4-design.md) | X4 Pro functions and screen design |
| [build.md](build.md) | ESP-IDF setup, build/flash, tests, web site access, CLI |
| [testing-on-device.md](testing-on-device.md) | Console, screenshots and made-up touches, `config test`, the FIDO2 suite |
| [hardware.md](hardware.md) | Pinout, display controllers, devices, eFuses |
| [hardware-locked.md](hardware-locked.md) | USB-locked X4 Pro: installing via CrossPoint |
| [hardware-sticky.md](hardware-sticky.md) | Seeed reTerminal Sticky (runs; no SD driver yet): pinout, devices, porting |
| [sticky-sd-plan.md](sticky-sd-plan.md) | Sticky microSD over SPI on the panel's bus (plan) |
| [storage-format.md](storage-format.md) | Store file format (header, key, vault/fido payloads, writes) |
| [storage-encryption.md](storage-encryption.md) | Store encryption, PSRAM store, SD for hundreds of keys (analysis) |
| [lionkey-update-plan.md](lionkey-update-plan.md) | LionKey fork: CTAP 2.2/2.3 features, EdDSA, U2F |
| [windows-ble-fido.md](windows-ble-fido.md) | Windows 11 BLE FIDO2 fix (GATT tail service) |
| [sources.md](sources.md) | Reference projects (local paths + git) |

Elsewhere: [utils/README.md](../utils/README.md) (board scripts),
[originalfw/README.md](../originalfw/README.md) (X4 Pro stock firmware backup),
[originalfw-sticky/README.md](../originalfw-sticky/README.md) (reTerminal Sticky stock firmware backup).
