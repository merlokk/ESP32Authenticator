# Architecture

## Functionality

Target and status. Screen design and the open questions: [x4-design.md](x4-design.md).

| Function | Status |
|---|---|
| FIDO2 key (CTAP 2.3, U2F) over BLE | done |
| FIDO2 / U2F over USB | done (CTAPHID, `usb.mode` serial+fido; not on the Sticky: no native USB) |
| BLE keyboard: types login / password / TOTP | done (a tap on the password list) |
| Password generator (as merlokk.com/password-generator) | done (a swipe right on the list; `passgen`: EFF / BIP-39 / SLIP-39 in the firmware, config.json `generator`) |
| TOTP codes | done (`crypto::Totp`, console `totp`, the list, the site) |
| PIN lock (6 digits, lockout after 10 tries, wipe PIN); the PIN and the seed phrase derive the storage key | done (PIN pad, console `pin`, the site) |
| Password records (site, user, password, TOTP): add / edit / delete | done on the console (`pass`) and the site; the screen shows and types them |
| Store file header (version, modification time) and rollback check (highest version in NVS) | done (`storefile`) |
| Encrypted stores: `vault.bin` and `fido.bin`, AES-256-GCM with a key from the PIN and the seed phrase (the same on every device with both and the files), loaded whole into PSRAM | done |
| Sync with the authentication server (`vault.bin`, `fido.bin`), conflicts resolved by hand | done (Settings > Server > Sync, console `server sync`) |
| Authentication server (`auth.merlokk.com`): registration, sign-in with the device's TOTP | device side done (Settings > Server, console `server`); the server is being written |
| X4 Pro screen: status bar, credential list, pages, settings | status bar, the password list (pages, typing, TOTP), swipes, PIN pad, the U2F / FIDO2 list, Settings done |
| Settings: frontlight, Wi-Fi | on the screen: frontlight, Wi-Fi (and the web site), Bluetooth, Server, Security, USB, Display (touch calibration), Power, date & time, about (two pages; the Sticky: no frontlight or USB, one page), Help (the "?" in the title: what the buttons do); also the console and the site |
| Time: SNTP, zones, clock | done |
| Battery: voltage, level, charging | done (CW2017 + charger STAT, console `battery`, BLE Battery Level, the status bar) |
| Wi-Fi, configuration site, console | done |
| Power-off: a wallpaper on the screen, deep sleep, Power wakes | done (Power held, x3 locked, idle or `off`; PNGs in `/sdcard/wallpapers`; the PIN kept through a sleep: `power.keepPinHours`) |

## Stack

| Layer | Choice |
|---|---|
| Framework | ESP-IDF (C/C++) |
| UI | LVGL 9 (`components/ui`: 480x800 portrait on the e-ink panel, status bar, tabs, PIN pad; GT911 touch as the pointer); also the USB console and the web site |
| Host link | BLE HID keyboard (types credentials), FIDO2 / U2F over BLE and USB HID |
| Network | Wi-Fi (client / AP / AP+client) and a configuration web site |
| Storage | `config.json` on SPIFFS; store files (`vault.bin`, `fido.bin`, encrypted) in `/sdcard/.authenticator` when the board has a card slot (no card: no stores, never a second set on SPIFFS), else SPIFFS |
| Memory | PSRAM for `malloc` over 4 KB, the NimBLE host's pools, Wi-Fi / lwIP / wpa `.bss` and our `EXT_RAM_BSS_ATTR` buffers; task stacks in PSRAM only for tasks that never touch the flash (NVS, SPIFFS, OTA: the cache is off meanwhile): `ui_push`, `keypad`, `led`, `timesync`, `server_due`, `wallpaper`, `usb_ctaphid`. Internal heap after boot ~127 KB free (was ~34 KB) |

Reference ESP-IDF + LVGL project: `../../ai-remote/approver-esp32` ([GitHub](https://github.com/merlokk/ai-remote/tree/main/approver-esp32)).

## Code layout

| Path | Contents |
|---|---|
| `main/` | `app_main`: OTA trial boot, NVS, SPIFFS, config, console, Wi-Fi manager + web server, BLE autostart |
| `components/` | app components (`cli`: USB command line; `config`: config.json; `wifimgr`: Wi-Fi policy + manager; `web`: configuration site, see Wi-Fi and web; `fido_ctap`: CTAP 2.3 core, see FIDO2; `timesync`, `timezone`: see Time; `totp`: Base32 / Base64 secrets and the previous/current/next windows, codes from `crypto::Totp`; `ui`: LVGL and the power-off wallpaper, see UI; `power`: power-off, see UI; `pin_policy`: PIN complexity rules (pure C); `storefile`: store file header, load/save with the rollback check; `vault`: passwords, see Passwords; `ota`: firmware updates, see Flash layout; `server`: the authentication server, see Server; `passgen`: the password generator, `passgen.h` pure, the EFF and SLIP-39 word lists, BIP-39 from `vault`) |
| `lib/` | third-party git submodules (`lionkey`: our fork, see FIDO2) |
| `bootloader_components/` | 2nd stage bootloader hooks: `power_latch` sets the Sticky's power latch ~25 ms after Power (`CONFIG_AUTH_BOOT_POWER_LATCH`, its `Kconfig.projbuild`; on in `sdkconfig.defaults.sticky`, the pins checked against the board class); the app would take ~1.5 s (image check, PSRAM test) and a short press would not start it. Only `idf.py flash` writes the bootloader, not OTA |
| `host_test/` | host tests (Unity, MSVC), no board: see Tests |
| `utils/` | host-side Python tools over the USB console (`device.py`: console session; `console.py`: any command, the raw log; `spiffs.py`: ls/info/rm/get/put; `wallpaper.py`: wallpapers on the card; `firmware.py`: `/sdcard/firmware.bin`, `ota sd`; `ble.py`: ble commands, `kb` text quoting; `screenshot.py`: the screen as a PNG; `second_device.py`: a second device on the server, for testing the sync), see [utils/README.md](../utils/README.md) |
| `devices/` | hardware drivers, one component per device (`hardware`: SoC info, eFuse, USB host connected; `usb`: the USB port, see USB; `spiffs_fs`: SPIFFS on `spiffs` at `/spiffs`, never formatted, it holds stock data on the X4 Pro; `ble`, `ble_kb`, `ble_fido`: see BLE; `wifi`: the radio (`wifi::Radio`), no decisions, stores nothing; `buttons`: GPIO buttons, polled, debounced 25 ms (`button_logic.h`, pure: debounce, short/long press from approver-esp32; single/double/... press: `MultiPress`, 400 ms gap; `key_events.h`, pure: one `KeyTracker` per button: pressed / released edges, long at 600 ms (fired while held), click xN 400 ms after the last release, a press is long or a click, never both; a finger down at boot is no press), pins from the board; `keypad`: the one owner of the board's buttons, a task polling every 10 ms, events in a queue (16, full: dropped and counted) for the UI, listeners called from the task (bindings), `Pressed()` / `HeldMs()` for the rest (FIDO2 presence), console `keys`; `rng`: the hardware RNG (`rng::Fill`, `rng::Hex`; `rng_logic.h`, pure: bytes as hex), true random while BLE or Wi-Fi is on, console `rng`; `crypto`: random bytes from `rng`, SHA-256, AES-256-CBC, AES-256-GCM, HMAC-SHA1 via PSA, HOTP/TOTP (`otp.h`, pure: counter, truncation); `clock`: `rtc::Clock`, see Time; `led`: one WS2812 from UART1, see Boards; `i2c_bus`: the board's I2C bus, leased (from approver-esp32), see Boards; `battery`: CW2017 fuel gauge and charger STAT, see Boards; `sd_card`: microSD over SDMMC (X4 Pro) or SPI on the panel's bus (Sticky), FAT at `/sdcard`, see Boards; `spi_bus`: the one SPI bus (SPI2), the panel and the Sticky's card, each holding it while its CS is low; `frontlight`: cool and warm LED strings on LEDC, see Boards; `buzzer`: the Sticky's transducer, a square wave on LEDC, sounds in their own task (`buzzer_logic.h`, pure: the sounds' tones), two beeps when FIDO2 waits for a press, console `buzzer`; `touch`: the GT911 on the leased I2C bus (`gt911_logic.h`, pure), polled by the keypad task, see Boards; `epd`: the e-ink panel (SSD1677 / UC8179 / UC8279 / SSD2677, detected), see Boards; `boards`: board classes, see Boards). `devices/config.h`: the board the firmware is built for |

## Config

`components/config`: `config.json` parsed into one fixed struct (cJSON).

- Always `/spiffs/config.json` (never on the card). Missing, too big (> 4 KB)
  or invalid: built-in default config (`kDefaultJson`), reason in `config info`.
  Nothing is written at boot.
- Missing fields take defaults, unknown fields are ignored (lost on save), an
  invalid value rejects the whole file.
- Save is atomic: `config.json.new`, remove, rename; boot finishes an
  interrupted write.
- Plain text, Wi-Fi passwords included: not in the encrypted stores
  (readable before the PIN); encrypting it is open
  ([storage-encryption.md](storage-encryption.md#plan), step 4).
- `pin`: `lockMinutes` (1..1440, default 10) after 10 wrong PINs; `wipe`:
  the wipe PIN as `<salt hex>:<SHA-256(salt || PIN) hex>` (set by
  `pin wipe set`, masked by `config show`), never the PIN itself.
  `complexity` (default true): a new PIN, vault and FIDO2, must pass
  `pin_policy.h` (no repeats, runs or common PINs).
- `power`: `idleMinutes` (0..1440, default 10, 0: never) off with nothing
  done; `idleMinutesUsb` (0..1440, default 0: never) the same on USB power
  (a host, or the charger charging); `keepPinHours` (0..168, default 0: the PIN after every wake) how
  long after a sleep a wake needs no PIN; `holdRail` (default true): GPIO1
  held high through the sleep (false: on the battery the power drops, no
  drain, the kept PIN lost).
- `server`: `host` (default `auth.merlokk.com`; empty or a host name /
  IPv4, HTTPS on 443), `email` (empty or 3..64 printable ASCII with one
  '@'), `statusMinutes` and `syncMinutes` (0, 1, 10, 30, 60; default 10, 0:
  never), see Server.
- `test`: development aids (`pin`, `autoPresence`), see
  [testing-on-device.md](testing-on-device.md#configjson-test). Never on a
  device with real secrets.
- `Data` is over a kilobyte: parsing stages it on the heap, never on a task
  stack (main 3.5 KB, console and httpd 4 KB; a stack copy overflowed main
  and boot-looped the board).

An example (the built-in default has no networks):

```json
{
  "wifi": {
    "active": false,
    "mode": "client",
    "hostname": "esp32-auth",
    "rounds": 2,
    "apWindowSeconds": 120,
    "ap": {"ssid": "esp32-auth", "password": "esp32-auth", "channel": 6},
    "networks": [
      {"ssid": "Home", "password": "password123"},
      {"ssid": "Office", "password": "", "ip": {"static": true, "address": "10.0.0.5",
        "netmask": "255.255.255.0", "gateway": "10.0.0.1", "dns1": "10.0.0.1", "dns2": ""}}
    ]
  },
  "internet": {"check": true, "intervalSeconds": 60, "timeoutMs": 2000, "failures": 2,
               "targets": ["8.8.8.8", "1.1.1.1", "9.9.9.9"]},
  "ble": {"active": false, "name": ""},
  "web": {"mode": "auto", "write": true, "user": "", "password": ""},
  "time": {"zone": "UTC", "server": "pool.ntp.org", "syncHours": 6},
  "led": {"brightness": 15, "idleBrightness": 7},
  "frontlight": {"brightness": 20, "warmth": 50, "offMinutes": 2, "offMinutesUsb": 0},
  "display": {"wallpaper": "grey", "fastRefreshes": 20, "fullFromPercent": 3, "touch": {"xScale": 1000, "xOffset": 0, "yScale": 1000, "yOffset": 0}},
  "power": {"idleMinutes": 10, "idleMinutesUsb": 0, "keepPinHours": 0, "holdRail": true},
  "pin": {"lockMinutes": 10, "wipe": "", "complexity": true},
  "usb": {"mode": "jtag"},
  "server": {"host": "auth.merlokk.com", "email": "", "statusMinutes": 10, "syncMinutes": 10},
  "generator": {"words": 5, "list": "eff", "separator": "-", "prefix": false, "capitalize": false, "digit": false, "symbol": false},
  "test": {"pin": "", "autoPresence": false}
}
```

`generator`: the password generator's choices, set on its screen: `words`
3..12, `list` eff / bip39 / slip39, `separator` one of `-` `.` `_` space or
empty, `prefix` (3-letter starts), `capitalize`, `digit`, `symbol`.

`wifi.active` / `ble.active` start the radio at boot. `ble.name`: the
advertised and GAP name, 1..29 bytes of UTF-8 (the scan response); empty:
the board's (`ble_name`: `ESP32 Auth`, X4 Pro `ESP32 Auth X4Pro`, Sticky `ESP32 Auth Sticky`), put into
the config at boot so a save keeps it. Applied at once (`ble name`, the
site); a paired host may show the old name until it reconnects. `wifi.mode`
`client` / `ap` / `apsta`; `hostname` 1..32 of `A-Z a-z 0-9 -`, no `-` at
either end. Up to 4 networks (no duplicate SSID), tried in order. Password: empty (open), 8..63 chars, or 64 hex digits. AP password:
empty (open) or 8..63 chars; `rounds` 1..10, `apWindowSeconds` 30..3600,
channel 1..13. Change the default AP password. `ip` (optional, per network):
`static` false or absent is DHCP (the typed fields are kept); with `static`
true address/netmask/gateway are required, DNS optional; dotted quads, no
leading zeros. `internet`: `intervalSeconds` 5..3600, `timeoutMs` 100..10000,
`failures` 1..10, up to 4 IPv4 `targets` (pinged: no names); `check` false:
none. `web`: `mode` `off` / `on` / `auto`, `write`, `user` (0..32, no `:`)
and `password` (0..64; auth only with both). `time`: `zone` a
table name (`date zones`) or a POSIX TZ rule; `server` a host name or IPv4,
empty: no sync; `syncHours` 0..168, 0: no sync. `led`: brightness ceilings in
percent, 0..100 (`idleBrightness`: resting states); colours are compiled in.
`frontlight`: `brightness` 1..100, `warmth` 0..100 (cool .. warm),
`offMinutes` / `offMinutesUsb` 0..1440 (0: never) the light goes off with
nothing done (on USB power). `display`: `wallpaper` `grey` / `bw`; `touch`
the calibration, `xScale` / `yScale` 500..1500 (per mille), `xOffset` /
`yOffset` -200..200 px, taken together (one bad value refuses the file). `usb.mode` `jtag` / `serial` /
`serial+fido` (the card reader is never saved).

## Tests

`host_test/`: plain CMake project built by MSVC (ESP-IDF's `linux` target
cannot link on Windows), Unity from ESP-IDF, cJSON from `managed_components/`
(run `idf.py build` once). `fakes/` shadows the few ESP-IDF headers used.
Pattern from approver-esp32. Suites (`host_test/test_*.cpp`): `config`,
`wifi_policy`, `reachability`, `web_auth`, `web_paths` (paths + server
policy), `web_settings`, `web_admin`, `clock`, `rtc` (BM8563 BCD, counters
<-> UTC, VL, write plan), `sd`, `frontlight`, `touch`, `epd`, `ui` (screen
turn, status, lists, navigation, settings views, dialogs, PIN pad), `wallpaper`,
`boards`, `timesync`, `timezone`, `led`, `buttons` (debounce, short/long,
single/double press, key events), `battery` (CW2017 VCELL, profile check,
init decision), `pin_policy`, `totp` (truncation against the RFC 4226 HMAC
values; the HMAC itself is checked on the board by `totp test`),
`storefile`, `vault` (records, seed phrase, PIN guard; the real `vault.cpp`
with fakes), `ota` (image check), `usb`, `passgen` (the word lists, uniform
draws, a password's parts, its bits), `buzzer` (sounds), `rng` (hex),
`server` (server_logic), `sync` (sync_logic), `firmware` (firmware_logic),
`nvs_show`; pure headers, plus the few sources
that run with fakes.

```powershell
host_test\run.cmd            # all suites
host_test\run.cmd config     # suites whose name contains "config"
```

`host_test/lionkey.sh` (`lionkey.cmd` from Windows): LionKey's own GoogleTest
suite (`lib/lionkey/test`), built by gcc in WSL with ASan/UBSan (MSVC cannot
build it: C VLAs).

## Boards

`devices/boards`: one class per board, deriving from `boards::Board`
(`board_spec.h`, pure): `id` (the server's board id), `hw_clock` (none,
BM8563, PCF8563: one driver), `display` (none, e-ink 800x480), `touch` (none,
GT911; on `i2c` or its own `touch_i2c`), `has_home_key`, `led` (none,
WS2812), `battery` (none, CW2017, BQ27220), `has_sd_card` (SDMMC 1-bit or
SPI sharing SCK / MOSI with the display), `has_frontlight`, and GPIOs for the
buttons (Left, Right, Power; Left is FIDO2 user presence) and every device
with the power switches' polarity, the charger (STAT polarity, enable, USB
present) and a power latch, and `fido_max_credentials` (the size of
`fido.bin`). Chosen at build time: `idf.py -DAUTH_BOARD=x4pro|sticky|dev`
-> `kBoardId` in `devices/config.h` ->
`boards::kBoard` (`board.h`, constexpr); `CheckPins` (no shared GPIO but
the SPI SD's SCK / MOSI, no USB/flash/PSRAM pin, every device has its pins, a
valid id) is a `static_assert` and a host test.

| Class | Board |
|---|---|
| `DevBoard` (`dev_board.h`) | bare ESP32-S3 dev board (YD-ESP32-S3 type): BOOT = Left on GPIO0, WS2812 on GPIO48, no RTC |
| `X4Pro` (`x4_pro.h`) | XTEINK X4 Pro, pins from [hardware.md](hardware.md) |
| `Sticky` (`sticky.h`) | Seeed reTerminal Sticky: Up = Left, Down = Right; builds, driver missing: SD over SPI ([hardware-sticky.md](hardware-sticky.md#porting)) |

`board_devices.h` carries it out: `boards::Init()` (the power latch, LED,
peripheral rail high, the charger on, the I2C buses, the clock: BM8563 /
PCF8563 if found, else the timer), `I2c()`, `TouchI2c()`, `Clock()`,
`Button(id)`, `PrintInfo()` (`board`), `BootDone()`.

I2C (`devices/i2c_bus`, from approver-esp32): one `i2cbus::Bus` owned by the
board (`boards::I2c()`), 400 kHz; a task borrows it with `Acquire()` (a
`Lease`, released by scope; a sequence under one lease is atomic). A busy bus
is a skip after 50 ms, never a block; `Recover()` clocks a stuck SDA free.

Battery (`devices/battery`): CW2017 at 0x63 and the charger STAT line
(GPIO21, high = charging). `cw2017_logic.h` (pure): registers, the 80-byte
BATINFO profile from the stock firmware, VCELL (14 bits x 312.5 uV), the init
decision: none / soft reset / profile upload. `battery::Init()` after
`boards::Init()`: the gauge keeps the profile while the cell is connected
(stock loads the same one), so it is only written when it differs. Readouts:
`battery` (console), `[battery]` in `hwinfo`, the BLE Battery Level
(`battery::Level()`, 100 without a reading).
On the Sticky a BQ27220 at 0x55 (`bq27220_logic.h`, pure): read only (the
maker's CEDV setup stays), checked by Control DEVICE_NUMBER = 0x0220; voltage,
SoC, current, charge, temperature, status; current and charge scaled by the
board's `gauge_sense_milliohm` (R46 100 mOhm against TI's 10: the gauge
reports a 7500 mAh design for the 750 mAh cell); `battery regs` dumps the
words. Charging: GPIO40 low (STAT, open drain, pulled up).

Touch (`devices/touch`, sequence from FreeInk): GT911, power GPIO2 active
low (50 ms), reset RST GPIO4 with INT GPIO10 low (address 0x5D; else high,
0x14), then it loads its own config (never written here). The keypad task
is its one owner: every 10 ms the status (0x814E), after a new frame (bit
0x80) the contacts (0x8150, 8 bytes each) and the clear. The capacitive
Home key (bit 0x10) is latched across frames (a still key makes none) and
is the keypad's fourth key (`ButtonId::kHome`, no GPIO): click / long
events like the others. Contacts are kept as the last frame for LVGL
(`touch::Contact`: the first contact; older than 100 ms, a lost lift frame,
counts as up). Console `touch` (info, `watch`), `[touch]` in `hwinfo`.

E-ink (`devices/epd`, from FreeInk, MIT; SSD2677 from Seeed, MIT): 800x480, 1 bit, MSB left, bit 1
white, 100 bytes a row. The controller is found at boot by reading FLG
(0x71) and VER (0x70) back over the data line (GPIO11 bit-banged as input,
two passes): an SSD1677 never answers, a UC81xx's VER byte 2 picks UC8179 or
UC8279, VER byte 0 = 0x07 is an SSD2677 (Sticky; UC-style commands, one plane
of 2 bits a pixel, old << 1 | new, the waveform latched for the panel's
temperature read back over 3-wire SPI before each refresh). `epd_logic.h` (pure): detection, the stock screenType map, the RAM
row order per controller (UC8179: 600 gates, bottom row first, padding
after; UC8279: padding first; SSD1677: a Y-down window; SSD2677: bottom row
first), BUSY polarity (SSD1677 high = busy, UC81xx and SSD2677 low = busy), the command bytes, the bezel
insets. The driver: SPI2 10 MHz mode 0, CS and DC by hand, planes through a
4 KB DMA buffer from a PSRAM frame; full and fast refresh (the old plane is
rewritten after each, so the next fast one diffs against the glass), the
panel powered off after each, deep sleep. Init draws nothing: the picture
on the glass stays. Console `epd` (info, test patterns, sleep).

Frontlight (`devices/frontlight`, from FreeInk): cool GPIO8 and warm GPIO9,
active high, LEDC 25 kHz / 10 bits (stock 7.x), LEDC channels 0 and 1.
`frontlight_logic.h` (pure): brightness 0..100 % to duty by a gamma-1.6554
table (1 % = 1 LSB, every percent distinct), warmth splits that total
between the strings (the sum stays the same; at warmth 50 each string gets
half, full power per string only at 0 or 100). Changes fade over 250 ms.
`config.json` `frontlight` {brightness 1..100 (default 20), warmth 50}: the
level `On()` lights; the on/off state is not kept, the light starts off.
Power x2 (`click x2`, a keypad listener in `main.cpp`) toggles it; console
`light <level>` (saved, lights it), `light on|off` (now only).

SD card (`devices/sd_card`): native SDMMC, 1-bit (X4 Pro), FAT at `/sdcard`,
mounted once at boot (`sd_card::Init()` after `battery::Init()`). Sequence from
FreeInk: power off 80 ms / on 120 ms (GPIO5, active low) before each
attempt, mount, then a real read of sector 0; the power stays on. While
the power is off CLK / CMD / D0 are driven low: pulled up, as a driver
leaves them, they feed the card and it never resets (after the card reader,
or a software reset after it: no answer until a hard reset).
`sd_policy.h` (pure): 40 MHz twice, then 20 MHz, at most 4 attempts; no
answer twice = no card; no FAT = left alone. Never formatted (the card holds
the reader's books). Long names in UTF-8 (`CONFIG_FATFS_API_ENCODING_UTF_8`).
No card-detect line (X4 Pro). Console `sd` (read-only), `sd mount` (again, as at
boot), `[sd card]` in `hwinfo`. `Lend` / `TakeBack`: the card reader (USB).
Measured: the stock 16 GB card mounts on the first attempt at 40 MHz, ~1 s
of boot.
No card-detect line (X4 Pro): the same `sd_watch` task polls the card every
5 s (`NextProbe`, pure): CMD13 to a mounted card (no answer twice 200 ms
apart: out, as on the Sticky), one quiet mount attempt at an empty slot
(none at boot or pulled out; no answer: power and lines off again), nothing
while lent or after a card answered without mounting (`sd mount`). The
driver's own log tags are muted for the probes.
Sticky: SPI (`sdspi`) on the panel's SPI2 (`devices/spi_bus`; the panel holds
the bus per CS pulse), mounted after `epd::Init`; 20 MHz twice, then 10 MHz;
only CS and MISO driven low in the power cycle; card detect read first (none:
`no card`, no attempt), then watched (`sd_watch` task, 100 ms, 500 ms steady,
`DetectFilter` pure): out locks the vault (`SetChangeHook`) and unmounts, in
mounts; no `Lend` (no USB).

LED (`devices/led`, from approver-esp32-yubikey): WS2812 driven by UART1 at
3.33 Mbaud, 6 data bits, TX inverted (two bit cells per character, no RMT);
a task shows what it was last told (`Animator` in `led_frames.h`, pure: solid,
beacon, blinks, a 9 s breath linear in perceived lightness; temporary
overrides). Ceilings from `config.json` `led` (default 15 % / 7 % idle), set
right after the config is read. Boot: red solid from the first
line of `app_main` (dark = hardware fault, red = firmware running), green
breathing at the idle ceiling when `app_main` is done. Overrides: blue solid
while the BLE keyboard types (until 1 s after the last key), yellow fast
blinking while FIDO2 reset waits for the 5 s hold (solid while held), yellow blinking
(500/500 ms) while FIDO2 waits for the button.

## Time

The clock is UTC; a zone is presentation only.

| Part | Role |
|---|---|
| `devices/clock` | `rtc::Clock` interface: carries UTC to the next boot (`Read`/`Write`, `KeepsTimeWhenOff`). `TimerClock`: the chip's RTC timer + state in RTC no-init memory, kept by software resets, lost at power-off. `Bm8563Clock`: the X4 Pro's battery-backed RTC on the leased I2C bus; `Read` waits for the next tick (up to 1 s) for millisecond precision, `Write` stops the chip, writes the counters and starts it on a second boundary (first tick 1.000 s after STOP clears, measured). `clock_math.h` (pure): date <-> Unix, believable range 2024..2099, the timer state (magic + FNV check). `bm8563_logic.h` (pure): BCD, counters <-> UTC, VL (time lost), the write plan |
| `components/timesync` | SNTP (`esp_netif_sntp`), one task, 1 s tick. `sync_policy.h` (pure, from approver-esp32): sync at boot / when the internet appears / every `syncHours`; no re-sync within 5 min of a good one (flapping link); failure retry 1 min doubling to 15 min. Internet = a client link with an address not reported offline by the check. An answer outside 2024..2099 is refused. The result goes to the board clock |
| `components/timezone` | `zones.h` (pure): 72 named zones -> POSIX rules, aliases (Europe/Kiev, GMT), a raw rule accepted; `timezone.h`: `TZ` + `tzset`, offset, DST |

Boot: `boards::Init()` sets the system clock from the board clock (if it has a
believable time), `config::Init`, then the zone; `timesync::Init` after the
Wi-Fi manager. The X4 Pro uses the BM8563 (UTC, as the stock firmware keeps
it); not found: the timer clock. Measured: after `date set` the RTC and the
system clock agree within 1 ms; after a reboot the system clock is within
10 ms of the PC's.

## UI

`components/ui`: LVGL 9.4 (`lvgl/lvgl`, as in approver-esp32, without
`esp_lvgl_port`), `ui::Init()` in `app_main` after `epd::Init` (`lv_init`,
esp_timer tick; with a panel: the display and the `ui` task).
`sdkconfig.defaults`: 1-bit colour (monochrome theme), refresh period 200 ms
(e-ink is slow; FreeRTOS tick stays 100 Hz: the LVGL tick is esp_timer),
Montserrat 20 / 24 / 28 / 32 / 48 (14 is LVGL's default), custom allocator `lv_mem_psram.c`: every LVGL
allocation (widgets, layers, draw buffers) in PSRAM, internal RAM only if
PSRAM is full, so Wi-Fi, BLE and the web server keep the internal heap.

Display: 480x800 portrait, I1, one screen buffer in PSRAM, DIRECT mode (LVGL
redraws dirty areas in place). On the last flushed area `ui_logic.h` (pure,
host-tested) turns the screen 90 degrees clockwise into the 800x480 panel
frame (portrait top = frame left, as held as a book; the bezel insets carry
over) into a pending frame; the `ui_push` task (4 KB) draws the latest one
with `epd::Refresh` (`RefreshPlan`: full after `display.fastRefreshes` fast
ones, 0 always full, or for a change of `display.fullFromPercent` of the
screen, 0 never; read before each refresh; a frame equal to the glass is
dropped). A screen may ask for its frame (`ui::AskRefresh`): full when a
dialog, the PIN pad or the FIDO2 prompt appears and when a shown password is
hidden (no ghost of it), fast for PIN dots, the held Yes and a dragged
slider (counted: the full one owed comes with the next frame); frames merged
while the panel draws keep the strongest ask, so the ui task keeps reading the touch through the second a
refresh takes (no tap lost). `ui::HoldPanel` keeps frames off the panel (a
wallpaper on it). `ui` task (8 KB stack, priority 3) runs `lv_timer_handler`; other tasks touch widgets only
inside `ui::Lock` / `ui::Unlock`. Measured on the X4 Pro (UC8179): turn 61 ms,
full refresh 1.9 s, stack used ~3.4 KB. The GT911 is LVGL's pointer, read
every 20 ms (the default 200 ms misses short taps); its coordinates are the
portrait screen's as they are (`TouchToScreen`, checked by eye: no swap or
flip).

Screens (`screens.cpp`; `status_logic.h`, `nav_logic.h`, `list_logic.h`
pure): the status bar on LVGL's top layer (over every screen and the PIN
pad): Wi-Fi (off: none; "..." trying, "!" no internet, "AP"), Bluetooth
("..." no host, "pair"), the microSD, the local time (once believable) and
the battery (icon by 25 %, charging mark, percent; moves by 2 % or more);
while FIDO2 waits, its prompt window covers the page (the bar stays). `main.cpp`
fills it (`ui::SetStatusSource`, every 0.5 s; the gauge every 30 s); a label
is set only when its text changed (each change is a fast refresh). The list:
the vault's records in the user's order, 6 a page; a row shows the site
(Montserrat 28), the TOTP code (32, redrawn each 30 s window), the user and
the password as `********` (24); one line over the rows says what a tap in
each quarter does; a tap in a quarter types the user, types the password, shows
the password (20 s, or a tap anywhere in the row, which then types nothing:
`list::OnTap`; wiped in LVGL's heap after) or types
the TOTP code (`ui::SetTypist` = `ble_kb::Type`, in the `ui_type` task; a
note says what happened). A tab per page at the bottom (none for one page),
at most 4: the row scrolls with the page, arrows where pages are hidden.
Left / Right pressed flip the pages (round), Home: page 1 (`ui::Navigate`,
queued from the keypad task; nothing under the PIN pad or while FIDO2
waits). The touch reports the finger's moves too: a swipe down from the top
quarter opens Settings (the frontlight, then a row per page, two pages of
them flipped by Left / Right; the board's `settings::Features`: no frontlight,
no block or light timers; no native USB, no USB row; the Sticky's fit one
page; `settings_logic.h`, the
texts and actions from `main.cpp` through `ui::SettingsHooks`; the Wi-Fi
window: `wifi_view_logic.h`, `ui::WifiHooks`, the scan and the saves in the
ui's own task; Bluetooth: `ble_view_logic.h`, `ui::BleHooks`; USB, Display
(touch calibration), Power and Security's PIN after sleep: `display_view_logic.h` (`PageOf`),
`ui::DisplayHooks`; Date & time:
`time_view_logic.h`, `ui::TimeHooks`; Security: `security_view_logic.h`,
`ui::SecurityHooks`, the PINs only in the ui's own task's job, wiped after; Web site:
`web_view_logic.h`, `ui::WebHooks`, the QR code by LVGL (`CONFIG_LV_USE_QRCODE`);
FIDO2 / U2F under Security (`fido_ctap_info`, Reset: `fido_ctap_reset`); the
FIDO2 prompt (`fido_prompt_logic.h` reads the request's CBOR / APDU before
the core, `main.cpp` adds the store's account, the window while the core
waits; Home x1 allows as Left does, x2 refuses as Right does); the
dialogs: `dialog.h` (`dialog_logic.h` the held Yes); the touch's
calibration: `touch_cal_logic.h`, applied to every real touch in `ui.cpp`), up from the bottom quarter the U2F / FIDO2
keys (`fido_ctap_list`, by site A to Z, 6 a page: site, user, made / alg /
kind; its pages flipped by Left / Right or the bar under it (‹, "1 / 2", ›, in the tabs' place); the count in its title; looked at
each 2 s, not while a request waits; a swipe left on a key: its trash can,
then "Delete this key?", No at once, Yes held 4 s, `fido_ctap_delete` in the
typing task: `fido_list_logic.h` `Remove`), a swipe right the password generator
(`components/passgen`: `passgen.h` pure; one password, its bits, the
choices from `ui::GenHooks` = config.json `generator`, saved in the typing
task; the bar New / Type, Left / Right the same, Home: a click types, a
double click goes back (`Input::kHomeYes` / `kHomeNo` from the keypad's
click events, 400 ms after the release, `buttons::ClickAnswer` as for FIDO2;
Home pressed does nothing there); typed by the typing task
from a copy, wiped with the screen), all with a back
arrow and the name over them; the arrow (the list at
its page), the opposite swipe or Home closes them (`nav::Classify`; a slid tap
is no tap). FIDO2 presence: Left or Home x1 allows, Right or Home x2 refuses
(OPERATION_DENIED, `deny_pressed` hook).

PIN pad (`pin_pad.cpp`, `pin_pad_logic.h` pure): shown while the vault is
locked (polled each second with `vault::GetState`, no lock): at boot unless
`power.keepPinHours` kept the key, after `pin lock`; gone when the vault
opens, from the pad or the console. Six dots and a 3x4 pad (clear, 0,
backspace); the sixth digit is checked by `vault::Unlock` in a task of its
own (the derivation holds the vault for a second or more). No store yet: a
new PIN typed twice; only where no vault.bin was ever taken (NVS kept
version 0): a file gone for a while (the card reader) asks the PIN as ever,
and the pad looks again each second until a key is typed. Under the dots: tries left, the lock's minutes (redrawn
each minute), too simple. Keys have no pressed look (no refresh for it). The
wipe PIN works here as on the console. Only with the touch.
Console `ui`; version in `version`.

Power-off (`components/power`): the X4 Pro has no power switch, so "off" is
deep sleep. Power held (600 ms, the keypad's long press), Power x3 (locked),
idle or console `off [lock] [wake <s>]`: the ui task stops (its lock is never
given back), frontlight off, BLE off (the host sees the link closed), a random
PNG from `/sdcard/wallpapers` (the stock firmware's folder) on the panel
(full refresh), the panel in deep sleep, wait for Power to be released, then
RTC ext1 wake on Power (low, RTC pull-up) and deep sleep. Held through sleep
(`power_logic.h`, as FreeInk's PowerManager): EPD RST high, SD and touch
power off, the frontlight's PWM pins low, and (unlike FreeInk) GPIO1, the
peripheral rail, high (`power.holdRail`): on the battery the board's power drops without it (a
cold boot, RTC memory lost); `power::Boot()` drives them to the same levels
and releases them first thing at boot. A sleep
the chip refuses (`esp_deep_sleep_try_to_start` returns): a restart, not a
drain at full current. Sticky (active-high switches): SD and touch held low,
the panel's switch high, the charger's CE low. It cuts its own power instead
(`OffWayFor`, pure): the latch cleared (`boards::CutPower`) on the battery
with no key kept and no timer wake: the rail drops, only the RTC keeps
running, Power boots it afresh; on USB power (GPIO9, VBUS / 2) the rail
stays, so deep sleep, as after a cut that left it running a second.
Held through sleep there too: the latch's D and clock high (a floating clock
could clear it, as Seeed holds them). The SSD1677 goes to deep sleep at
once: its analog part is off after every refresh, and another power-off
(0x22 = 0x03) never drops BUSY (Sticky: the 30 s timeout, Power dead). A wake is a reboot: the screens, the PIN again,
unless the key was kept. Kept key (`power.keepPinHours`, not after Power x3
or `off lock`): right before the sleep the vault key (`vault::CopyKey`) goes
into RTC memory (`RTC_NOINIT`: kept in deep sleep and resets, lost with the
battery) with the sleep time and a checksum (`Kept`, pure); `Boot()` takes
it out only after a deep-sleep wake and wipes RTC memory; then, with the
board clock in the system clock, `TakeKept` checks the time (from the
sleep, under the hours, a 2-minute slack back; the clock lost: no) and
`vault::Open(key)` opens the stores (another key in the file: locked,
nothing counted). Without secure boot and with the download mode open,
whoever holds the device could read it (as the 6-digit PIN can be brute-
forced offline from the files today). Idle (`power.idleMinutes`, read live):
a task checks every 5 s; activity is any key event, a touch press, BLE
typing, a FIDO2 request (start and end), a web request. On USB power (a
host: Serial/JTAG SOF or TinyUSB configured; the charger charging; or the
board's VBUS line, `battery::UsbPower`, Sticky GPIO9)
`power.idleMinutesUsb` applies instead (default 0: never); unplugged, the
battery's idle time starts then. The pairing window keeps it on and the idle
time starts when it ends. The same task turns the frontlight off after
`frontlight.offMinutes` (`offMinutesUsb` on USB power) with nothing done;
a touch or a button lights it again (only if idling put it off). Wallpaper (`wallpaper.cpp`,
`wallpaper_logic.h` pure): the PNG read whole into PSRAM (up to 4 MB),
LVGL's lodepng (`LV_USE_LODEPNG`; it returns an `lv_draw_buf_t`, RGBA),
grey (BT.601, alpha on white), centred (480x800 fills; larger is cropped),
Atkinson dither (cleaner whites than Floyd-Steinberg on engravings), turned
onto the panel. `display.wallpaper` (config.json, `config wallpaper`): `grey`
(default) dithers to 4 evenly spaced levels and draws them with
`epd::RefreshGrey` where the panel has grey (UC8179, SSD2677; else B/W), `bw` to 1 bit.
Grey (`epd_logic.h`, FreeInk's Direct mode as CrossPoint's sleep images): the
stock gray_full power registers and LUTs after a fresh init, the level's low
bit in the old plane, the high bit in the new one, one refresh (1.6 s on our
unit). The next B/W refresh re-inits, drives every pixel once (old = the frame
inverted, fast) and then runs full (2.6 s together): no grey shows through. No folder or no PNG: the screen stays as it was. Console
`ui wallpaper` draws one without sleeping; `sd put` / `sd rm`
(`utils/wallpaper.py`) write only plain `*.png` names into the folder and `firmware.bin` in the
root (`ota sd`, `utils/firmware.py`): the rest of the card stays read-only to
the console.

## USB

Not on the Sticky (`has_native_usb` false): its console is UART0 through a
CH343P, so no USB modes, FIDO2 over USB or card reader; `usb::Init` is not
called. `devices/usb`: one port, three saved modes (`usb.mode`, `usb mode`,
Settings > USB > USB port) and the card reader for a while, switched
at once, no restart; the host sees
the old device leave and the new one arrive. `usb_logic.h` (pure): modes,
product IDs, line endings.

| Mode | Port |
|---|---|
| `jtag` (default) | the chip's USB Serial/JTAG (303a:1001): console, flashing, JTAG |
| `serial` | TinyUSB (`espressif/esp_tinyusb` 2.4) on the OTG controller: CDC-ACM (303a:4001) |
| `serial+fido` | the CDC-ACM and a FIDO2 / U2F HID key (303a:4005) |
| `reader` | the CDC-ACM and the microSD card as a USB drive (303a:4003); for a while: `usb reader [on\|off]`, the screen's USB port, never saved |

- The PHY is one: Serial/JTAG out = its D+ pull-up off (override) 100 ms,
  then TinyUSB takes the PHY; back = `tud_disconnect`, 100 ms, TinyUSB
  uninstalled, the Serial/JTAG driver (maps the PHY back), its pulls
  written back to the reset values (the override's values outlive it and a
  software reset: D+ left without its pull-up, the port never came back,
  not even in the ROM, until BOOT). A TinyUSB failing: back on the
  Serial/JTAG (`usb`: the step and the error).
- Before `esp_restart` and deep sleep, and at boot, the OTG controller is
  reset and the PHY given to the Serial/JTAG: the ROM, the bootloader and
  the download mode are always there. Flashing over USB: `jtag` first.
- stdin / stdout / stderr are `/dev/authusb` (our VFS) following the port;
  the command line is our own linenoise task over it (esp_console's REPLs
  are bound to one device). Output during a switch, or 50 ms not taken by
  the host, is dropped, never waited for; the CDC needs no DTR (TinyUSB's
  FIFO keeps the latest). TinyUSB's debug output is off (the ROM printf,
  the Serial/JTAG, is off the PHY then).
- FIDO2 (`usb_fido`): CTAPHID framing and channels from LionKey
  (`core/ctaphid.c`), 64-byte reports every 5 ms; a link task (INIT, PING,
  WINK, CANCEL, BUSY to other channels, the 2 s transaction timeout) and a
  worker running the CTAP core (12 KB); KEEPALIVE for CBOR and MSG. The
  core's hooks go to the transport whose worker runs the request; its
  credentials say "by USB". python-fido2 suite over HID (2026-10-25): 87
  passed, 21 skipped (destructive, fill, reset, BLE).
- `power`: a USB host = Serial/JTAG SOF or TinyUSB configured, not suspended.
- Card reader: the vault locks first (the PC may change the files; the PIN
  loads them again), a window covers the screens (Finish, in a task of its
  own). It ends (the mode before it back) at Finish, `usb reader off`, an
  eject on the host, or the host gone 3 s (unplugged, asleep: TinyUSB
  unmounted or suspended; a watch task, 0.5 s). The eject: esp_tinyusb's
  auto-mount is on only to tell it (SCSI START STOP UNIT or unmount: its
  mount to the app at `/usbdrive` starts, never formatted, undone with the
  drive); TinyUSB's own weak `tud_msc_start_stop_cb` sits in the object that
  calls it, so a `--wrap` never sees the call. `sd_card::Lend`: FAT unmounted, the card initialised
  alone at the mount's clock; esp_tinyusb's MSC on it (`do_not_format`; 8 KB a transfer:
  ~0.8 MB/s read, ~0.9 MB/s write on the X4 Pro). Back: the drive deleted
  (queued writes first), `sd_card::TakeBack` mounts FAT as at boot (seconds).
  Inquiry strings stay esp_tinyusb's ("TinyUSB TEST MSC Storage").

## BLE

NimBLE, peripheral, one connection. The stack starts at boot only with
`ble.active` (`ble boot on`); else `ble on`.

| Driver | Role |
|---|---|
| `ble` | stack on/off, advertising (HID + FIDO UUIDs), bonding (NVS), DIS (serial number = base MAC) + Battery services; profile drivers register GATT services and GAP listeners before `ble on` |
| `ble_kb` | HID over GATT keyboard; types ASCII with a US layout |
| `ble_fido` | FIDO BLE transport (service 0xFFFD, CTAP 2.1 BLE framing, MTU fragmentation; at MTU 23 the worker waits for free NimBLE mbufs instead of dropping frames); CTAP is a pluggable handler run in a worker task (MSG meanwhile: ERR_BUSY; CANCEL and KEEPALIVE frames), default answers "not supported" |

Security:
- IO capability DisplayOnly: the device shows a 6-digit passkey, the host types it (MITM-protected, LE Secure Connections).
- New hosts pair only inside the pairing window (`ble pair`); other pairing attempts are rejected. Opening it drops the current link, and bonded hosts reconnecting inside it are dropped, so the new host gets the only connection.
- One connection at a time. `ble use` picks the target bond: keys released on the old host, link dropped, advertising filtered (accept list) to the target; a non-target bonded host that still gets through is dropped after encryption. Without a target the accept list holds all bonds (no bonds: no advertising), so a host with a stale bond cannot reconnect in a loop; a bonded host that fails to encrypt is dropped.
- Unauthenticated (Just Works) links are dropped; HID reports and FIDO characteristics require an authenticated link.
- Windows 11 WebAuthn finds the FIDO service by Find By Type Value and fails (`_GetFidoGattService` 0x800710DF) unless its end handle matches Read By Group Type (NimBLE: 0xFFFF for the last service only): a tail service is registered after all profiles, see [windows-ble-fido.md](windows-ble-fido.md).
- GATT layout changes (hash in NVS `ble/gatt_hash`) are indicated to bonded hosts as Service Changed, so they re-read the table without re-pairing.

## Wi-Fi and web

Ported from approver-esp32 (`../../ai-remote/approver-esp32`, firmware.md
§10.9, web.md §10.16). Three layers:

| Layer | Role |
|---|---|
| `devices/wifi` (`wifi::Radio`) | join a network / be an AP / scan; no decisions. Stack (netifs + `esp_wifi_init`, ~40 KB) taken lazily, given back on stop. AP runs as APSTA so a scan works. Credentials never in the driver's NVS store |
| `wifimgr::Policy` (`wifi_policy.h`) | pure state machine, host-tested: which network, when to give up, when to be an AP |
| `wifimgr::Reachability` (`reachability.h`) | pure, host-tested: internet check rounds, online / offline / unknown |
| `wifimgr` manager | one task, 200 ms tick: radio status → policy events, policy actions → radio, SSIDs/passwords from config; ICMP echo (`esp_ping`) for the internet check |

Modes (`wifi.mode`, `wifi.active` false = off):
- `client`: networks in turn (last good first), gap between networks, growing
  backoff between rounds; after `rounds` passes, or at once when no network
  is left (none configured / every password refused), a temporary AP for
  `apWindowSeconds` (held open while a station is on it, endless with no
  networks), then the walk again. A wrong password is skipped until the
  window ends or the list changes; a drop while online is not a refusal.
- `ap`: the AP only.
- `apsta`: the AP always, plus the client walk; instead of the AP window it
  rests `apWindowSeconds` between cycles. While the station scans/joins, the
  AP follows its channel (one radio).

On a client link:
- Static address per network: set on association (DHCP client stopped first);
  a DHCP network after a static one starts the DHCP client again.
- Internet check: a round when the link comes up, then every
  `intervalSeconds`; targets in turn from the last one that answered, one
  reply = online; `failures` consecutive failed rounds = offline; unknown
  without a link or before the first answer. Never touches the link.
- Settings edits restart the walk (`wifimgr::Apply`, drops the link); the
  internet check settings do not (`ApplyInternetCheck`).

Web site (`components/web`): `esp_http_server` on port 80, pages embedded in
the firmware (`www/`), one stylesheet+script file fetched after the page.
`web.mode`: `off`, `on` (any network), `auto` (only while our AP is up).
Reconciled on the manager's tick, before its pump: the server closes its
socket before the radio destroys the netif (the other order is a null call),
and never starts without lwIP (an assert).

| Route | |
|---|---|
| `GET /`, `/*.html`, `/app.js` | pages: front (network, device), settings (BLE state and name, wallpaper, frontlight, idle off, `holdRail`; each control set and saved at once), passwords, FIDO2, Wi-Fi settings, device (the `devstatus` dump), hardware info and firmware update (from device), restart. Whitelist of names/extensions; anything else, e.g. `/config.json`, is the 404 page |
| `GET /api/status` | firmware, heap, SPIFFS, Wi-Fi (IP, MAC, internet), AP, BLE, FIDO (readiness, requests, credentials stored of max, store bytes, PIN set and attempts, signature counter, file version and modification time; `fido_store` false while a request holds the store, `fido_off` why FIDO2 is off), wallpaper, frontlight (present, on, level), `idle_minutes`, `hold_rail`, microSD (`sd`: mount outcome or `none`, CID name, card and FAT bytes, free), vault (`vault` state, records, wrong PINs, PIN lock left). No secrets |
| `GET /api/devstatus` | the console's `devstatus` dump (stdout swapped for the request) |
| `GET /api/hwinfo` | the console's `hwinfo` dump, the same way (eFuse key purposes and flags only, no NVS values) |
| `GET /api/settings`, `POST /api/settings` | GET: writable, limits, Wi-Fi state, mode, AP, networks (with `ip`), `ble.name` (the rest comes from `/api/status`). POST: `wifi` {`mode` (`off` = `wifi.active` false, `client`, `ap`, `apsta`), `ap`, `networks` (with `ip`; absent `ip` keeps the current one)}, `ble.name` (not empty; applied to the radio at once), `display` {`wallpaper` (`grey` / `bw`), `fastRefreshes` 0..200, `fullFromPercent` 0..100}, `frontlight` {`brightness` 1..100, `warmth` 0..100} (applied to the light at once), `power` {`idleMinutes`, `holdRail`; not `keepPinHours`}; the settings page saves each. Whitelist; passwords write-only (absent/null keeps, `""` clears); all-or-nothing; memory only |
| `GET /api/wifi/scan` | access points (hidden/duplicate names dropped) |
| `POST /api/action?do=save\|reload\|retry\|light-on\|light-off` | save config.json / reload it / put Wi-Fi settings on the radio / the frontlight on or off (not saved) |
| `POST /api/reboot?confirm=reboot` | restart |
| `GET /api/firmware` | running slot / version / OTA state (`trial`, `confirm_in` s), next slot, the image refused at the last boot (`rolled_back`), the job (writing / done / failed, bytes, error), `/sdcard/firmware.bin` (version, size, check of its head, the same as running, `foreign` + `project`: another firmware), `refusal`: why an update cannot start now |
| `POST /api/firmware/upload?confirm=update` | the app `.bin` as `application/octet-stream`; checked while it streams, written to the next slot, restart. Needs `web.write`, the vault not locked, no trial boot. `&confirm=another`: another project's image too |
| `POST /api/firmware/sd?confirm=update` | the same with `/sdcard/firmware.bin`, in a task; the page polls `GET /api/firmware` |
| `GET /api/vault` | store state, PIN tries / lock, records: id, site, user, whether a password / TOTP secret is set, modified. Never a password or secret |
| `GET /api/vault/totp?id=N` | the record's code for the current window and the seconds left |
| `POST /api/vault/add\|set\|delete` | `{site, user, password, otp}` / `{id, any of them}` (absent keeps, `otp: ""` removes; all checked before any is written) / `{id}`. `otp`: Base32, or `base64:<Base64>` (kept as Base32) |
| `POST /api/vault/move\|sort` | `{id, position}` (0-based list place; past the end: last) / `{}` (by site, then user): the device's list order; the page shows it with up / down and to the top / bottom per record and "Sort A to Z" |
| `POST /api/vault/unlock\|lock` | `{pin}` (the wipe PIN answers as a wrong one) / `{}` |
| `POST /api/vault/seed-new` | `{pin}` with the store open (both stores re-keyed), `{}` while there is no store: a new seed phrase from the hardware RNG; its words are in the answer (`seed`), once. `GET /api/vault` has `seed_id`, `file_seed_id`, `has_file` |
| `GET /api/fido`, `POST /api/fido/delete` | store info and credentials (site, user, resident, U2F, made when / by; the page marks U2F ones with a badge) / `{credential: 64 hex}` |

- Basic auth over every route when `web.user` and `web.password` are both set
  (console only: `web login`); the header is compared to the encoded expected
  value, never decoded, constant-time. Not TLS.
- `web.write` false: settings, actions, vault / FIDO2 changes and updates
  refused (403), pages read-only; the restart still works.
- Vault / FIDO2 POSTs (`web_admin.h`, pure): a field whitelist, only
  `Content-Type: application/json` (a cross-site form cannot send it without
  a preflight), the body and parsed strings wiped after use; logs carry the
  verb and outcome only.
- Costs ~7 KB of internal heap while up.
- Names from the air (SSIDs) are inserted as text, never as HTML; JSON strings
  are escaped.
- Front page (polls `/api/status` every 5 s; a click on the lamp, top right,
  reads it at once): Network (Wi-Fi state and mode,
  network, signal, address static/dhcp, MAC, internet, AP), Bluetooth (BLE,
  keyboard, FIDO2 readiness and counts), Security (PIN: locked / unlocked,
  wrong PINs, lockout; FIDO2 keys with a bar of the slots used, amber from
  80 %, red from 90 %; FIDO2 PIN and attempts left; signature counter; file
  version and change time; why FIDO2 is off, if it is), Device (local time and zone,
  time sync, uptime, heap, PSRAM, SPIFFS with a bar of the space used, amber
  from 80 %, red from 95 %; the microSD, connected and free space, a bar amber
  from 90 %, red from 98 %, hidden without a slot; firmware).
- Settings page: BLE name, power-off wallpaper, frontlight, `idleMinutes`,
  `holdRail`, each set and saved at once.
- Pages and `app.js`: `ETag` = the app's ELF hash, `no-cache` (see Flash
  layout): a reflash is picked up without Ctrl+F5.

## FIDO2

`components/fido_ctap`: LionKey CTAP 2.3 core (`lib/lionkey`, git submodule:
our fork [merlokk/lionkey](https://github.com/merlokk/lionkey), branch
`esp32auth`, of [pokusew/lionkey](https://github.com/pokusew/lionkey)) behind
`ble_fido` and `usb_fido` (USB HID, `usb.mode` serial+fido). API: `fido_ctap_init(hooks, store)`,
`fido_ctap_request(msg) -> response`.

- Crypto: lionkey's table with RNG, SHA-256, AES from the `crypto` driver;
  P-256 on lionkey's micro-ecc (no ECC accelerator on the S3; its `uECC_*`
  symbols are renamed `lk_uECC_*`, NimBLE's tinycrypt has the same names).
- Store: `fido.bin` in the store directory (`/sdcard/.authenticator` with a
  card slot, else `/spiffs`; see Passwords) = store header + lionkey's RAM log, AES-256-GCM
  with the vault's key (Passwords), rewritten whole through a temp file on
  every change, compacted at load. FIDO2 is off from boot until the PIN
  (`fido_ctap_set_key` through `vault::Hooks`) and again after `pin lock`;
  a plain file, or one with another seed or key id, is refused. A PIN or
  seed change re-keys it (`fido_ctap_stage_key` / `commit_key`).
- Store header (`components/storefile/store_header.h`, pure, host-tested):
  80 bytes, plain, in front of every store file: magic `ESAF`, format 3, kind,
  cipher (0 plain, 1 AES-256-GCM: the header is its associated data),
  **version**, payload length, **modification time** (UTC, 0 unknown), nonce,
  PBKDF2 iterations and salt, **key id**, **store id** (8 random bytes made
  with the store, kept by every write and re-key: copies of one store on
  synced devices share it), **seed id** (SHA-256(seed entropy), 4 bytes).
  Other formats are refused (no migration: format 2 files were re-keyed once
  on a PC). Every write: version = max(file,
  NVS) + 1; NVS `fido/store_ver` keeps the highest version accepted (written
  after the file, only when it grows). At boot a file below it is a
  rollback: refused and left as is, FIDO2 off (`fido_ctap_stopped_reason`,
  console and site); `fido2 reset confirm` writes an empty store over it. A
  file above NVS (power loss after the file, or a synced copy) is accepted.
  No file at all with a version kept (deleted, SPIFFS formatted) is refused
  too (an old copy would otherwise follow an empty one); `fido2 reset`
  starts an empty store above the kept version. A save is .tmp, remove, rename: at boot a .tmp with no
  file is taken, a .tmp next to the file dropped. The sync rule: `sync_logic.h` (see Server). Max credentials: the board's
  `fido_max_credentials` (dev board 20 on SPIFFS, X4 Pro and Sticky 125 on the SD card;
  1..128: LionKey lists at most 128 per site and 128 sites); lionkey stores
  non-discoverable ones too, one more gets KEY_STORE_FULL. The RAM log
  (`FIDO_CTAP_STORE_BYTES`: 1 KB per credential + 2 KB, 22 KB for 20) and the
  compaction buffer are in PSRAM (internal RAM if that fails). Next to each credential the store keeps a
  origin item of its own (key 0x100, ignored by lionkey; fixed little-endian
  layout in `ctap_file_storage.h`, it travels with the store when devices
  sync): credential ID, transport and the host's BLE identity address, the
  creation time (UTC, 0 without a believable time), this authenticator's base
  MAC (which device made it). Made, replaced and deleted with the credential;
  shown by `fido2 list`. A file larger than the log (limit lowered)
  is not loaded or touched: FIDO2 stays off.
  The signature counter is in NVS (`fido/sign_count`), kept by reset.
- User presence: a fresh press of Left (GPIO0, BOOT on the dev board; Up on the Sticky) or
  Home clicked once (debounced by the keypad task; `buttons::ClickAnswer`,
  400 ms after the release, counted only within the wait) within 30 s; a
  fresh Right press or Home clicked twice refuses (OPERATION_DENIED); KEEPALIVE every 300 ms; CANCEL aborts the wait.
- Reset (authenticatorReset): the dev board (no display) only within 10 s
  after the core starts (boot or PIN unlock; lionkey; the window restarts
  after a successful reset), boards with a display (X4 Pro, Sticky) any time (the screen says a
  reset is asked); then a 5 s hold of Left or Home (Right refuses; CTAP 2.3 longTouchForReset, getInfo 0x18 = true; a hold
  released early is not a refusal, the next press starts over; 30 s, CANCEL as
  above). The window is the board's `fido_reset_window_s` (0 = any time).
- U2F (CTAP1) over BLE and USB HID (CTAPHID_MSG): register / authenticate
  / version (LionKey fork `ctap1.c`); a self-signed per-device attestation
  certificate; the BLE service offers U2F 1.2 and FIDO2.
- authenticatorConfig (LionKey fork): toggleAlwaysUv, setMinPINLength
  (only raises; a PIN below it must be changed: forcePINChange),
  enableLongTouchForReset; kept in `fido.bin` (storage key 4), cleared by a
  reset. minPinLength extension: the minimum PIN length goes to up to 8 sites
  set by setMinPINLength (storage key 5, SHA-256 of the RP IDs). PIN complexity
  policy (`pin.complexity`, or setMinPINLength until a reset): getInfo 0x1B,
  the `pinComplexityPolicy` extension. Algorithms: ES256 (micro-ecc) and
  EdDSA / Ed25519 (COSE -8, -19; Monocypher), the host's first choice. hmac-secret
  also at makeCredential (`hmac-secret-mc`, PRF at create). Read-only credential
  management with a persistent pinUvAuthToken (`pcmr`, storage key 7,
  dropped by a PIN change or a reset). U2F attestation key and certificate:
  storage key 6; the encIdentifier device id: key 8. Attestation: packed (self) or `none` on
  request (`attestationFormatsPreference`). getInfo encIdentifier / encCredStoreState
  (encrypted with the persistent token; a random device id, a hash of the store).
  Built-in UV: `uv: false` (supported, not configured; the PIN on the device
  later), requests only logged. getInfo versions: U2F_V2, FIDO_2_0, FIDO_2_1,
  FIDO_2_3. Details: [lionkey-update-plan.md](lionkey-update-plan.md).
- Console (`fido2 info|list|delete|reset`): `fido_ctap_info/list/delete/reset`.
  A mutex serialises them with CTAP requests (a request holds it for its whole
  run, button wait included; the console waits 1 s, then "busy"). The console
  reset is authenticatorReset without the window / button rule. A delete flags
  the item in RAM; the file written right after holds only live items.
- An SD store for hundreds of keys: [storage-encryption.md](storage-encryption.md).
- Tests: `tests/fido2` over BLE and USB HID (results:
  [testing-on-device.md](testing-on-device.md#fido2-suite-testsfido2), USB above).

## Passwords

`components/vault`: `vault.bin` in the store directory (`StorageDir()` in
`main.cpp`: `/sdcard/.authenticator` when the board has a card slot, made
at boot; no card or not mounted: no stores until a reboot with one; else
SPIFFS).

- Records (`records.h`, pure, host-tested): site (1-96 bytes), user (0-96),
  password (0-128), TOTP secret (Base32, normalized, up to 64 characters;
  `base64:<Base64>` is taken and kept as Base32);
  UTF-8 without control characters. A site may have several users; (site,
  user) is unique without ASCII case. In the user's order (the screen's
  and the site's): a new record goes last, `Move` puts one elsewhere,
  `SortByName` sorts by site, then user; serialized in that order (format
  2; format 1 files, kept sorted by name, are read sorted). Each record has
  a stable ID (never reused) and its own modification time.
- File: store header (kind 2, AES-256-GCM, random nonce per write; the header
  is the associated data) + the serialized records + tag. Loaded whole and
  decrypted into PSRAM at unlock, rewritten whole on every change (version,
  `.tmp`, rollback check as for `fido.bin`, through `storefile/store_io`).
  A write that fails reloads the file: the change is undone.
- Locked from boot until the PIN (console `pin <6 digits>`, or `test.pin`
  in config.json): nothing is decrypted before. No file yet: the first PIN
  makes an empty store and the key. A wrong PIN (the derived key id differs
  from the header's) leaves it locked; on an open store it changes nothing.
  `pin lock` wipes the key, records and the FIDO2 store from memory.
- Key: HKDF-SHA256(salt = seed entropy, IKM = PBKDF2-HMAC-SHA256(PIN, salt),
  6000 iterations, ~0.9 s on the S3 via PSA; info `ESAF store key`); salt,
  count, the key id (SHA-256("ESAF key id" || key), 8 bytes) and the seed id
  in every store header. Another device with the PIN, the seed phrase and the
  files (a sync server, which needs neither) derives the same key; checked by
  re-keying the files on a PC (Python `cryptography`). The files alone do not
  open; a flash dump has the seed too, and then a 6-digit PIN falls in
  minutes: see storage-encryption.md.
- Seed phrase (`seed_phrase.h`, pure, host-tested): BIP39, 12 English words =
  128 random bits (hardware RNG) + a 4-bit checksum; entry takes any case and
  4+ letter starts. Kept as words in `/spiffs/seed.txt` (never on the card).
  The first store makes one; `seed set <words>` (locked) takes another
  device's; `seed new` / `set` with the store open (and the PIN) re-key both
  stores as a PIN change, `seed.txt.new` renamed with them (`FinishCommit`
  at boot). A file naming another seed: `kWrongSeed`, no PIN counted. Shown
  only on request with the PIN (`seed show <pin>`) or once by `seed new`
  (console, site).
- PIN or seed change (needs the store open, and fido.bin loaded if it
  exists): a new key (new salt); both stores are written from memory to `<file>.new`, then
  the marker `pinchange`, then each `.new` renamed over its file, then the
  marker removed (`storefile::Stage` / `BeginCommit` / `Promote` /
  `EndCommit`). At boot, before any load, `storefile::FinishCommit`: with
  the marker the `.new` files are complete and renamed; without it they are
  dropped and the old PIN stands.
- Lockout (`pin_guard.h`, pure, host-tested): 10 wrong PINs in a row
  (unlock, or the old PIN of a change) lock PIN entry for `pin.lockMinutes`,
  then 10 more tries. Count and deadline (UTC) in NVS (`vault/pin_fail`,
  `vault/pin_until`): a reboot resumes the lock with a known clock, else
  (or with a deadline further than a full lock) starts it again. While
  running it counts on the uptime clock.
- Wipe PIN (`pin.wipe`): checked first, before any key derivation and also
  while locked out. It removes `vault.bin`, `fido.bin` (and any `.new`,
  `.tmp`, marker) and their kept versions (the next PIN starts afresh),
  wipes the key and records from memory, deletes the seed phrase (a new one
  with the next store) and stops FIDO2 (`fido_ctap_wipe`
  through `vault::Hooks`). Then it
  answers as a wrong PIN: same result and count (it can start the lock),
  one key derivation, the same log line; the erase adds ~0.4 s. It must
  differ from the PIN (checked when set, on a PIN change and a reset).
- Refused (rollback, missing while a version is kept, malformed, does not
  decrypt): left as is, the store is off; `pass reset confirm` (with the key
  in) or `pass reset confirm <pin>` (a new key from that PIN: `fido.bin`
  then needs `fido2 reset`) writes an empty store over it.
- PSRAM: ~1.2 KB per record of the board's `max_records` (dev board 50, X4
  Pro and Sticky 500): the records, the plaintext and the file body buffers.
- Console `pass`; passwords are never printed (list shows "set"), only typed
  in (they stay in the up-arrow history).

## Server

`components/server` (`server_logic.h` pure, host-tested): the device's
account on the authentication server (`config.json` `server.host`).

- Registration (Settings > Server > Register, asked first, then the e-mail on
  the keyboard; console `server register [email]`): a new ECDSA P-256 private
  key (32 bytes from `rng::Fill`, drawn again when PSA refuses the scalar)
  and a 20-byte TOTP secret replace the old ones in `/spiffs/server.bin`
  (plain, as `seed.txt`; written `.new`, remove, rename). Then
  `POST https://<host>/register`, `Content-Type: application/jwt`, the JWT
  as the body (not in the URL: servers log URLs): ES256, header
  `{"alg":"ES256","typ":"JWT"}`, payload `{"email", "serial"` (eFuse
  OPTIONAL_UNIQUE_ID, hex), `"mac"` (base MAC), `"totp"` (the secret, base32),
  `"pub"` (0x04||X||Y, base64url), `"iat"}`, signed by the new key (it
  proves holding it). 2xx: registered, the answer's `clientId` kept;
  anything else leaves the new key unregistered, the refusal's Problem
  Details `type` (or OAuth `error`) on the Last line ("refused: no open
  window", "refused: the clock is off", "on another account", 502 "the
  server's backend is down"). The server checks the signature and keeps the
  serial and the public key; the user signs in there with the TOTP code the
  page shows.
- `server.bin`: `SRV2`, flags (key, registered), key, TOTP secret, the
  registration and last-status times (int64 LE), the client id (36, NUL
  padded), 109 bytes. `SRV1` (73 bytes, no client id) still loads:
  registered, but no sign-in until registered again.
- Sign-in: `POST /connect/token` (form: `client_credentials`, the client id,
  a client assertion: ES256, `typ` `client-authentication+jwt`, iss = sub =
  the client id, aud `https://<host>/`, a random jti, exp = iat + 300 s,
  signed by the device's key). The access token stays in PSRAM until
  `expires_in` (30 s early: signed in again), never logged; a 401 signs in
  again once.
- Status: `POST /api/device/status` (`firmware`, `board`
  (the board's `id`: `x4pro` / `sticky` / `dev`), `mac`, `wifi`, `ble`,
  `battery`, `uptime`, `time`, the stores' header
  versions `passwordsVersion` / `passkeysVersion`, the phrase's `seedId`),
  signed in first. Its
  own task (`server_due`, 4 KB, a look every 5 s): the first once registered
  with a client id, Wi-Fi online and the clock set (at the boot, or when
  Wi-Fi first connects), then every `server.statusMinutes` (0 never, 1, 10,
  30, 60; default 10), a failed one again in a minute. The answer's `time`
  sets Clock. Settings > Server > Configure:
  a row per interval (a tap: its choices on a page of their own, saved) and
  "Send the status now"; console `server report`.
- Sync (`sync_logic.h`, device-protocol.md: Stores): `vault.bin` and
  `fido.bin` by their headers (store id, version, nonce). NVS `srvsync`
  keeps the write both sides had at the last sync, so a change on either
  side shows (`POST /api/device/stores/heads`): only ours: upload (`POST
  /api/device/stores/files`, the file as it is); only the server's: download
  (`GET .../files/{store}/{seed}/{kind}?above=`) to `<file>.dl`, taken by
  `vault::Adopt` (kind, seed id, store id, a version above the kept one, the
  GCM tag) once the PIN is in; both: a conflict. A store never synced (the
  NVS record also names the seed id: a `seed set` makes the store a new one
  to sync; a record without it, from older firmware, counts as ours) looks
  at the account's stores under its seed id first (`GET
  /api/device/stores?seedId=`), an empty one even when its own upload is
  there (not kept before the PIN): none: upload; one and ours empty: taken
  (its store id from then); else a conflict, with several the person picks
  one (up to 4, newest sync first: Server > Sync > Which copy?, `server
  sync take <store> <n>`). A 409 (another device first) with
  ours changed: a conflict. Another key on the server's copy (the PIN
  changed on another device): its PIN asked; this device takes that key for
  both stores (a PIN change's commit), so its PIN becomes that one. Runs in
  the server's task: the first once registered and online, then after each
  change (the stores' versions, the PIN coming in: a look every 5 s; 10 s
  after the last write, so edits in a row go as one; the upload sends the
  file as it is then and keeps its header as the synced copy, a download
  is not taken over a write made since heads) and
  every `server.syncMinutes` (0: only by hand), a failed one again in a
  minute (a write while it runs, or one that taking a copy makes, starts
  another); a store waiting for a person stops it until resolved: Server >
  Sync, per store "Keep mine" (written again above the server's version,
  uploaded) or "Take server's" / "Type its PIN"; console `server sync`,
  `server sync keep|take passwords|passkeys [pin]`. Status bar: the sync
  icon (off: not registered, an arrow: changes to send or take, "!": waits
  for you). Another seed phrase's stores never open here; Sync shows them
  (`GET /api/device/stores`, every phrase's, on Sync now and at most every
  10 min): how many, and one by its seed id: ours moved there (our store id,
  newer: the phrase changed on another device, type it), another device's
  own phrase, or ours under an old phrase.
- Firmware (`firmware_logic.h`): after each status that went through (and on
  Server > Firmware's opening or "Check the server"; console `server
  firmware [check]`), `GET /api/device/firmware?board=`; the 8 newest by
  version (`x.y.z-<commits>`, the hash orders nothing) kept, newest first.
  One newer than the running firmware: the status bar's download icon and
  "new: <version>" on the Server page's Firmware row. A release tapped:
  asked (Yes held), then `GET /api/device/firmware/{id}/image` in 64 KB
  `Range` pieces on one connection, each from where the slot stands (a cut
  one costs its rest; a 5xx, 408, 429 or no answer asked again 2 s later,
  5 in a row with nothing: given up; any other refusal ends it), into
  `ota::Begin(kServer)` (its check as it streams, the progress window); the
  SHA-256 must be the release's, then `ota::End` and the restart (trial
  boot). Any release can go in, an older one too (asked as such); console
  `server firmware install <#>`.
- Connected: `GET https://<host>/api/device/ping` answered 200
  `{"status":"ok","time":N}` (anything else: "not the server: HTTP n", or no
  answer); while the page is shown, at most once a minute, with Wi-Fi online
  and the clock set (console `server check`). `time` gives the device's clock
  against the server's in whole seconds (no milliseconds in the protocol:
  +-1 s resolution). Clock, always with the seconds: "same (+1 s)" within 2 s,
  "+12 s ahead", "-185 s (3 min)"; from 15 s ", bad", from 60 s ", critical"
  (the server's TOTP check, 30 s steps). Over 10 min off, Register is refused
  (the server would refuse `iat`). Status sent: the last status the server took.
  Protocol: `../ESP32AuthenticatorServer/device-protocol.md`.
- Requests run one at a time in a task of their own (10 KB stack); TLS
  through the certificate bundle, mbedTLS allocates in PSRAM
  (`CONFIG_MBEDTLS_EXTERNAL_MEM_ALLOC`: internal RAM beside BLE and Wi-Fi
  ran out in `mbedtls_ssl_setup`), software AES (the hardware's DMA wants
  internal bounce buffers for PSRAM data), Wi-Fi's and lwIP's buffers in
  PSRAM (`CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP`, 6 static TX buffers: else a
  session's traffic left ~1 KB of internal RAM, and the PIN check's task and
  the SD card's reads failed); answers are read into a PSRAM buffer. The
  JWTs and the access token are never logged: the registration's carries
  the TOTP secret.

## Flash layout

The firmware `.bin` must be compatible with the stock reader firmware: some
readers have the USB flasher disabled, so they are flashed through the reader's
own OTA path. Keep the stock X4 Pro partition table, 16 MB, dual OTA:

| Name | Type | Offset | Size |
|---|---|---|---|
| nvs | data/nvs | 0x009000 | 0x005000 |
| otadata | data/ota | 0x00E000 | 0x002000 |
| app0 | app/ota_0 | 0x010000 | 0x7E0000 |
| app1 | app/ota_1 | 0x7F0000 | 0x7E0000 |
| spiffs | data/spiffs | 0xFD0000 | 0x014000 |
| coredump | data/coredump | 0xFE4000 | 0x01C000 |

- On the X4 Pro only the app `.bin` is replaced: it runs on the **stock
  bootloader** (ESP-IDF 6.0.1). Bootloader settings in our `sdkconfig` do not
  apply there, so the app must not depend on them.
- The stock bootloader has app rollback enabled. A new app must call
  `esp_ota_mark_app_valid_cancel_rollback()` after it boots, or the bootloader
  falls back to the old slot.
- Our own updates (`components/ota`; web site Device > Firmware update,
  console `ota`): the app `.bin` from the browser or `/sdcard/firmware.bin`
  into the next slot. `image_check.h` (pure, host-tested) streams the image:
  magic, chip ESP32-S3, chip and eFuse block revision within the image's
  range, project name `esp32-authenticator` (another firmware, the reader's
  or CrossPoint, only when asked: `ota sd force`, `confirm=another`),
  segment table, size within the slot, XOR checksum, exact length. The slot
  is erased only once the head (header + app descriptor) passed; then
  `esp_ota_end` checks the SHA-256 and the image, and only then the boot slot
  is switched. A failed update leaves the running slot untouched.
- While it writes, a window over every screen (the PIN pad too; taps and
  buttons do nothing): version, source, a bar in 5 % steps (`ui::ShowUpdate`,
  `dialog_logic.h`), then *Installed* (restart) or *Not installed* with the
  reason (closes after 8 s).
- Trial boot: the new app boots `PENDING_VERIFY`; `ota::BootDone()` (end of
  `app_main`) confirms it 30 s later (`ShouldConfirm`). A panic, watchdog or
  reset before that rolls back, and so does a boot not done in 2 min
  (`ota::Boot`'s timer restarts it, `ShouldGiveUp`); `rolled_back` / `ota`
  show the refused version. No update starts while the running app is on
  trial.
- Pages are served with `ETag` = the app's ELF hash and `no-cache`: a browser
  gets 304 until the firmware changes.
- Stock X4 Pro Wi-Fi OTA accepts only an encrypted `.xota` package
  (`encrypted_v1`): the image is AES-encrypted with a per-channel key and
  checked against `plain_sha256` after decryption. We do not build `.xota`
  ourselves: we ship a plain app `.bin`, and the CrossPoint unlocker-tool
  packages and flashes it.
- Source: [crosspoint-tools unlocker: Flash layout & OTA state](https://github.com/crosspoint-reader/crosspoint-tools/blob/master/unlocker-tool/README.md#flash-layout--ota-state), [FreeInk X4 Pro doc](https://github.com/Free-Ink/freeink-sdk/blob/main/docs/xteink-x4pro-support.md#partitions-16-mb-dual-ota).
