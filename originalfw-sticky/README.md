# reTerminal Sticky stock firmware backup

Read-only backup of our reTerminal Sticky taken on 2026-11-29 (esptool/espefuse
v5.3.1, COM4, CH343P USB-UART at 921600; 2 Mbaud gave corrupt blocks).
Nothing was written to flash or eFuses.

## Device

| Item | Value |
|---|---|
| Chip | ESP32-S3 (QFN56) rev v0.2, dual core 240 MHz, 40 MHz XTAL |
| PSRAM | 8 MB embedded, AP_3v3 |
| Flash | 32 MB, JEDEC 0xef/0x4019 (Winbond W25Q256), quad, image header DIO 80 MHz |
| VDD_SPI | forced 3.3 V by eFuse (`VDD_SPI_FORCE`): the GPIO45 strap does not matter |
| MAC | 1c:29:04:3f:7e:30 |
| eFuse BLOCK3 (user data) | `04 e0 ff 65 25 79 63 01 83 0c` then zeros (not text) |
| Security | secure boot off, flash encryption off, key blocks empty, USB/download mode enabled |

## Stock firmware

| Item | Value |
|---|---|
| Bootloader | ESP-IDF v5.4, built Sep 20 2026 09:29:30 |
| App | `reterminal_template` 1.2.0, ESP-IDF v5.4, built Sep 22 2026 11:33:39 ("Seeedash" app, board code `reterminal_e1005`) |
| App ELF SHA256 | 95907e74ff0b3dde7cb03759ee041e7ba167470892db2ef45d2b4c22afff4c04 |
| Running slot | app0; app1 empty |
| Cloud | `sensecraft-hmi-api.seeed.cc` (SenseCraft, MQTT, OTA `/api/v1/firmware/ota`), voice `wss://sensecraft-sticky-voice.seeed.cc/xiaozhi/v1/`, `api.tenclass.net/xiaozhi/ota/` |
| Drivers seen in strings | SSD1677 / SSD2677 (gray4) / UC8179 EPD, BQ27220, GT911, LSM6, LittleFS, NimBLE, esp_https_ota |

NVS keys (values not recorded here): `board.uuid`, `voice.client_id`,
`Reminder.entries`, `Battery.fcc`, `UserCfg.language`, `UserCfg.boot_dirty`,
the AP channel, PHY calibration. No Wi-Fi credentials stored.

## Partition table (0x8000)

| Name | Type | SubType | Offset | Size | Used |
|---|---|---|---|---|---|
| nvs | data | nvs | 0x9000 | 500K | 8 KB |
| otadata | data | ota | 0x86000 | 8K | yes |
| phy_init | data | phy | 0x88000 | 4K | empty |
| app0 | app | ota_0 | 0x90000 | 6144K | 3.1 MB |
| app1 | app | ota_1 | 0x690000 | 6144K | empty |
| sys_storage | data | littlefs | 0xc90000 | 9408K | 17 files, 4.4 MB: fonts (`font_cn.fpack` 3.8 MB, TTFs), UI images, `sys_manifest.json` |
| usr_storage | data | littlefs | 0x15c0000 | 10240K | 156 files, 1.8 MB: apps as `.elf` + `manifest_*.json` (ai_usage, clock, design, note, photo, todo, weather), `/apps/*` assets |
| coredump | data | coredump | 0x1fc0000 | 256K | empty |

## Files

- `sticky_full_32MB.bin`: whole flash, MD5 90a2fa99084d2ae7df8a4f1542d4ce4f,
  confirmed by `esptool verify-flash` (on-chip digest).
- `partition_table.bin` / `.csv`: 0x8000..0x9000 and its decoding.
- `parts/`: bootloader and app0 (trimmed to the used size), nvs, otadata,
  sys_storage, usr_storage (whole); file names carry the flash offset. Empty
  partitions are not stored.
- `efuse_summary.txt`, `efuse_dump.txt`: all eFuse fields and raw blocks.
- `SHA256SUMS`.

## Restore

Back to the stock firmware (from the repo root, inside the IDF profile):

```
python -m esptool -p COM4 -b 921600 write-flash 0 originalfw-sticky/sticky_full_32MB.bin
```

The `.bin` files are not in git (`.gitignore`): keep a copy of this folder
outside the repo. This restores NVS too (device UUID, settings). Seeed also
publishes its factory images:
[OSHW-reTerminal-Sticky/firmware](https://github.com/Seeed-Projects/OSHW-reTerminal-Sticky/tree/main/firmware).
