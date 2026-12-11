# Hardware — Seeed reTerminal Sticky

Second target board: a 3.97" e-ink ESP32-S3 terminal with touch, three
buttons, sensors and magnets. The board class exists (`devices/boards/sticky.h`,
`BoardId::kSticky`); the port is done, its limits under [Porting](#porting). From the schematic (Rev 01,
2026-06-05), Seeed's docs and its ESP-IDF example (see [Sources](#sources));
checked on our unit since 2026-11-29 where it says so.

## Specs

| Item | Value |
|---|---|
| MCU | ESP32-S3R8 (bare chip, 8 MB octal PSRAM inside), 40 MHz crystal, chip antenna ECT818000500 |
| Flash | 32 MB W25Q256JVEIQ (JEDEC 0xef/0x4019 on our unit), quad, 3.3 V: VDD_SPI forced by eFuse |
| Radio | 2.4 GHz Wi-Fi, BLE 5.0 |
| Display | 3.97" e-ink, 800×480 B/W, 4 grey levels, 235 PPI; SSD1677 or SSD2677 (detected); 24-pin FPC, booster on the board (GDR / RESE), BS1 low: 4-wire SPI |
| Touch | GT911 capacitive, own I2C bus, own power switch; Y mirrored against the screen (y 0 at the bottom: `touch_pins.flip_y`) |
| Frontlight | none |
| Input | Power (GPIO4, also switches the power on), Up, Down; Reset in a hole (CHIP_PU) |
| LEDs | green: USB power present (no GPIO); red: charging (BQ25616 STAT, GPIO40) |
| Buzzer | FUET-5018 transducer through a CJ2324 FET, GPIO48 |
| Sensors | SHT40 (temperature, humidity), LSM6DS3TR-C (IMU) |
| Microphone | MSM261DDB020 PDM, left channel, own power switch |
| Storage | microSD (ST-TF-003J), own power switch; D1 / D2 not wired: SPI or 1-bit SD only |
| RTC | PCF8563M on an always-on LDO (RTC_3V3); its INT switches the board on |
| Battery | 750 mAh, BQ27220 fuel gauge (100 mOhm sense), BQ25616 charger: 555 mA charge, 937 mA input limit, 4.2 V |
| Power | TPS631000 buck-boost VSYS → 3.3 V (1 A), switched on by the Power button, the RTC alarm or USB 5 V; kept on by a latch (see [Power](#power)) |
| USB | USB-C to a CH343P USB-UART only (UART0), DTR / RTS auto-reset; ESP32-S3 USB pins carry the microphone |
| Size | 106×65.5×7.3 mm, 70 g, IP40, N52 magnets in the corners |

## Pinout

| GPIO | Net | Notes |
|---|---|---|
| 0 | I2C1 SCL (sensors) | boot-strap; also the CH343P auto-boot (`UART_BOOT`) |
| 1 | I2C1 SDA (sensors) | |
| 2 | I2C0 SCL (touch) | 4.7 k pull-up to the touch rail |
| 3 | I2C0 SDA (touch) | 4.7 k pull-up to the touch rail |
| 4 | `PWR_BUTTON` | active-LOW, 10 k pull-up; through a diode from the power key; deep sleep wake |
| 5 | Button Up | active-LOW, 10 k pull-up + 100 nF |
| 6 | Button Down | active-LOW, 10 k pull-up + 100 nF |
| 7 | `BFG_INT` + `6D_INTn` | BQ27220 GPOUT (diode, 10 k pull-up) and the IMU INT1 on one line: INT1 must be open-drain, active-low |
| 8 | SD CS (DAT3) | 10 k pull-up |
| 9 | `PWR_IN_VOLT` | USB 5 V / 2 (5.1 k / 5.1 k): ADC1, or HIGH = USB present |
| 10 | SD power enable | active-HIGH (TPS22916, 100 k pull-down) |
| 11 | SD card detect | LOW = card in; no pull-up fitted (R45): use the internal one |
| 12 | SD MISO (DAT0) | 10 k pull-up |
| 13 | SPI SCK | panel + SD (CLK) |
| 14 | SPI MOSI | panel SDA + SD CMD |
| 15 | EPD CS | |
| 16 | EPD DC | |
| 17 | EPD RST | |
| 18 | EPD BUSY | |
| 19 | Mic CLK | 22 R; USB D− on the chip: native USB unusable |
| 20 | Mic DATA | USB D+ on the chip |
| 21 | Touch INT | 10 k pull-up to the touch rail |
| 38 | Mic power enable | active-HIGH (TPS22916) |
| 39 | `EN_BAT_CHGn` | charger CE, active-LOW: LOW = charge |
| 40 | `CHARGE_STATE` | BQ25616 STAT, open drain: LOW = charging (lights the red LED) |
| 41 | Touch RST | 10 k pull-up to the touch rail |
| 42 | Touch power enable | active-HIGH (TPS22916) |
| 43 | UART0 TX | 499 R, to the CH343P |
| 44 | UART0 RX | |
| 45 | `PWR_HOLD` | the latch's D; boot-strap (VDD_SPI), ignored: the eFuse forces 3.3 V (our unit) |
| 46 | `PWR_LOCK` | the latch's clock (rising edge), 1 M pull-down; boot-strap |
| 47 | EPD power enable | active-HIGH (TPS22916) |
| 48 | Buzzer | active-HIGH, 100 k pull-down |

Not on a GPIO: the BQ25616 PG (`VSYS_PG`), the RTC CLKOUT. The Seeed example
reads GPIO9 as "charging": it is USB present; charging is GPIO40.

## I2C devices

| Bus | Addr | Device |
|---|---|---|
| I2C1 (SDA 1 / SCL 0), 2 k pull-ups | 0x44 | SHT40-AD1B |
| | 0x51 | PCF8563M RTC |
| | 0x55 | BQ27220 fuel gauge (R46 100 mOhm, NTC NCP15XH103 on BIN) |
| | 0x6A | LSM6DS3TR-C IMU (SDO low) |
| I2C0 (SDA 3 / SCL 2), 4.7 k pull-ups | 0x5D / 0x14 | GT911 (by INT at reset; INT pulled up) |

## Power

- On: the Power key pulls the gate of the P-FET Q2 low (VSYS → the
  TPS631000 EN). The RTC INT (`VDD_3V3_ENn`) does the same: an RTC alarm
  starts a board that is fully off. USB 5 V drives EN through a diode: on
  USB the 3.3 V rail is always on.
- Kept on: a 74AHC1G79 D flip-flop on 3.3 V; its Q turns on Q7, which holds
  Q2's gate low. Firmware: `PWR_HOLD` (D) HIGH, then a rising edge on
  `PWR_LOCK` (clock). Off: `PWR_HOLD` LOW, a rising edge on `PWR_LOCK`, the
  rail drops once the key is released (on the battery only). The app gets
  there ~1.5 s after Power (bootloader image check ~0.6 s, PSRAM test
  ~0.7 s): our bootloader sets the latch first (`bootloader_components/`).
- The RTC stays powered (RTC_3V3 LDO from VSYS, diode-ORed with 3.3 V), so
  the time survives a real power-off; RTC memory and the vault key do not.
- Rails switched by TPS22916 (active-HIGH, 100 k pull-down): panel, touch,
  SD, microphone. The touch pull-ups sit on the touch rail.
- Seeed's example sleeps instead (Hold AI ~2 s): HIGH held on GPIO45, 46, 47;
  LOW on touch EN and RST, mic EN, SD EN, buzzer; GPIO4 as the EXT1 wake.

### On and off (our firmware)

Tried on our unit, on USB and on the battery: Power starts it every time.

- Off (Power held, Power x3, idle, `off`): wallpaper, panel asleep, Power
  released, then one of two (`power::OffWayFor`):
  - cut: on the battery, no PIN kept (`power.keepPinHours` 0 or locked), no
    timer wake. The latch cleared, the rail drops: nothing runs but the RTC;
    a cold boot, the PIN again.
  - deep sleep: on USB (GPIO9 high: 5 V keeps the rail on, a cut would not
    hold), a PIN kept, or a timer wake. Power (GPIO4, ext1 low) wakes it;
    also after a cut that left it running 1 s (USB came, Power pressed).
- On from a cut: the rail lives only while Power is held until the latch is
  set; the bootloader sets it ~25 ms in (`CONFIG_AUTH_BOOT_POWER_LATCH`),
  the app would take ~1.5 s and a short press would not start it. A
  bootloader comes only with `idf.py flash`, never by OTA.
- Held through deep sleep: the latch's D and clock high (a floating clock,
  1 M pull-down only, could clear it and drop the power), the panel switch
  and RST high, SD and touch switches low, the charger's CE low.
- At boot the touch rail goes on before its I2C bus: the bus pull-ups sit on
  that rail.
- SSD1677 sleep: straight to deep sleep (0x10). Its analog part is off after
  every refresh; another power-off (0x22 = 0x03, activate) never drops BUSY:
  30 s lost before the sleep, Power dead meanwhile (the old "wakes 1 in 10").
- The RTC alarm as a start (INT on Q2): not used.

## Porting

Done (`sticky.h`): the board class (Up = Left,
Down = Right, Power; no Home key, frontlight or WS2812; `id` `sticky` for the
server); the latch set first in `boards::Init()`, the charger enabled
(GPIO39 low); the sensors bus as `I2c()`, the GT911 on its own (`TouchI2c()`)
with active-high power; PCF8563 on the BM8563 driver (first tick 0.5078 s, not
1.000 s); charging = GPIO40 low (pulled up); the panel's power switch on and
the SD CS high before the panel starts; the console on UART0 (CH343P,
`sdkconfig.defaults.sticky`, no `usb::Init`: `has_native_usb` false). Flashed
on our unit 2026-11-29: console, SSD1677 (detected as the default: FLG reads
0xff), GT911, the three buttons, PCF8563, charging on GPIO40 work. The rest:

- Battery: done, the BQ27220 read only (firmware 0x2002, sealed; our unit: 750
  of 750 mAh, design 7500 raw: x10 for R46); USB present (GPIO9, a plain
  input) read: `battery`, and USB power for the idle time.
- Display: SSD1677 on ours. The probe reads nothing there (FLG / VER 0xff,
  0x00 with no microSD in: the data line is shared), so the default SSD1677
  driver runs, and it draws: an SSD2677 takes UC81xx-style commands (PSR,
  DTM1, 0x12) and would show nothing. SSD2677: driver
  written from Seeed's `ssd2677.c` (found by VER byte 0 = 0x07; 2 bits a
  pixel, temperature waveforms, grey), not yet seen on a unit: the row order
  (bottom first) is derived, check `epd test edges` on one.
- microSD: done, SPI (`sdspi`, 20 MHz, 10 MHz on retries) on the panel's SPI2
  (`devices/spi_bus`, MISO GPIO12); stores in `/sdcard/.authenticator`. The
  panel holds the bus for each CS pulse (its CS is by hand across
  transactions), never across BUSY; mounted after `epd::Init` (its probe
  bit-bangs SCK / MOSI). Power cycle before an attempt: only CS and MISO
  driven low. Card detect (GPIO11) read before mounting: no card, no attempts
  (tried: `sd` says `no card`), then polled every 100 ms by `sd_watch`
  (500 ms steady): pulled out, `vault::Lock` then unmount; put in, mounted
  (the PIN loads the stores). Tried both ways on our unit.
  Tried on our unit (3.8 GB SDHC): a 700 KB upload intact while the panel
  refreshed. Console uploads (`sd put`, `spiffs write`) read UART0 here.
- USB: console over UART0 / CH343P only. No USB FIDO2/U2F HID, no TinyUSB
  modes, no USB card reader: FIDO2 over BLE only. Flashing: plain `idf.py
  flash`.
- Flash: 32 MB needs 4-byte addressing on quad flash (ESP-IDF: experimental);
  else use 16 MB of it. Our own partition table (no stock one to keep).
- Power-off: done, tried on USB and on the battery
  ([On and off](#on-and-off-our-firmware)).
- Buzzer: done, heard on our unit (`devices/buzzer`, LEDC timer 1 / channel 2, a 50 % square
  wave, 2400 Hz as Seeed's; held low in sleep). Two beeps when FIDO2 waits
  for a press (not under `test.autoPresence`); console `buzzer`.
- Extras (optional): IMU, SHT40, microphone.

## Stock firmware

Our unit: `reterminal_template` 1.2.0 (Seeedash, ESP-IDF v5.4), its own 32 MB
table (app0 / app1 6 MB each, two LittleFS: fonts and apps); backup and
details: [originalfw-sticky/README.md](../originalfw-sticky/README.md).

## Sources

- [Schematic (PDF)](https://files.seeedstudio.com/wiki/reterminal_sticky/res/reTerminal_Sticky_Schematic_diagram_260609.pdf), KiCad, Rev 01, 2026-06-05, 10 sheets
- [Seeed: hardware overview](https://www.seeedstudio.com/sticky/docs/en/device-guide/hardware-overview/), [ESP-IDF basics](https://www.seeedstudio.com/sticky/docs/en/device-guide/esp-basics), [Arduino peripherals](https://www.seeedstudio.com/sticky/docs/en/device-guide/arduino-peripherals)
- [OSHW-reTerminal-Sticky](https://github.com/Seeed-Projects/OSHW-reTerminal-Sticky): ESP-IDF example ([`pin_config.h`](https://github.com/Seeed-Projects/OSHW-reTerminal-Sticky/blob/main/examples/esp-idf/dashboard/main/pin_config.h), `board/board.cpp`, `devices/sticky_*.cpp`, `components/seeed_epaper`: SSD1677 / SSD2677 / UC8179 drivers), factory firmware
