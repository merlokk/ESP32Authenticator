# Hardware — Seeed reTerminal Sticky

Second target board (planned): a 3.97" e-ink ESP32-S3 terminal with touch,
three buttons, sensors and magnets. Not yet supported by the firmware: what
it needs is under [Porting](#porting). From Seeed's docs and the ESP-IDF
example `pin_config.h` (see [Sources](#sources)); nothing here is measured on
a unit yet.

## Specs

| Item | Value |
|---|---|
| MCU | ESP32-S3 (module not stated) |
| Flash | 32 MB QSPI |
| PSRAM | 8 MB octal, 80 MHz |
| Radio | 2.4 GHz Wi-Fi, BLE 5.0 |
| Display | 3.97" e-ink, 800×480 B/W, 4 grey levels, 235 PPI; SSD1677 or SSD2677 (detected) |
| Touch | GT911 capacitive (own I2C bus) |
| Frontlight | none |
| Input | AI/OK (power, GPIO4), Up, Down; Reset in a hole (CHIP_PU) |
| LED | red/green charging LED by the USB-C port, not on a GPIO |
| Buzzer | PWM, GPIO48 |
| Sensors | SHT40 (temperature, humidity), LSM6DS3TR-C (IMU) |
| Microphone | PDM |
| Storage | microSD over SPI (shares SPI2 with the panel), card detect |
| RTC | PCF8563 |
| Battery | 750 mAh, BQ27220 fuel gauge, BQ25616 charger |
| USB | USB-C through a CH343P USB-UART bridge (UART0); native USB pins carry the microphone |
| Size | 106×65.5×7.3 mm, 70 g, IP40, N52 magnets in the corners |

## Pinout

| GPIO | Function | Notes |
|---|---|---|
| 0 | I2C1 SCL (sensors) | boot-strap pin |
| 1 | I2C1 SDA (sensors) | |
| 2 | I2C0 SCL (touch) | |
| 3 | I2C0 SDA (touch) | |
| 4 | Button AI/OK (power) | active-LOW, pull-up; deep sleep wake (EXT1, any low) |
| 5 | Button Up | active-LOW, pull-up |
| 6 | Button Down | active-LOW, pull-up |
| 7 | IMU INT | LSM6DS3TR-C |
| 8 | SD CS | keep HIGH while the panel is set up |
| 9 | External power detect | input, HIGH = USB present (the example reads it as "charging") |
| 10 | SD power enable | active-HIGH |
| 11 | SD card detect | LOW = card in |
| 12 | SPI MISO | SD only |
| 13 | SPI SCK | panel + SD |
| 14 | SPI MOSI | panel + SD |
| 15 | EPD CS | |
| 16 | EPD DC | |
| 17 | EPD RST | |
| 18 | EPD BUSY | |
| 19 | Mic CLK | PDM; USB D− on the chip: native USB unusable |
| 20 | Mic DATA | USB D+ on the chip |
| 21 | Touch INT | |
| 38 | Mic power enable | active-HIGH |
| 39 | Charger enable (`EN_BAT_CHGn`) | active-LOW: drive LOW to charge |
| 41 | Touch RST | |
| 42 | Touch power enable | active-HIGH |
| 43 | UART0 TX | to the CH343P |
| 44 | UART0 RX | |
| 45 | Power hold | drive HIGH first thing; boot-strap pin (VDD_SPI) |
| 46 | Power lock | drive HIGH; boot-strap pin |
| 47 | EPD power enable | active-HIGH |
| 48 | Buzzer | LEDC PWM |

Power-up order (Seeed example): GPIO45, GPIO46 HIGH → 100 ms → SD CS HIGH, SD
power on → I2C1 → panel → touch → SD.

## I2C devices

| Bus | Addr | Device |
|---|---|---|
| I2C1 (SDA 1 / SCL 0), 400 kHz | 0x44 | SHT40 |
| | 0x51 | PCF8563 RTC |
| | 0x55 | BQ27220 fuel gauge (Seeed: 100 mOhm sense resistor, not the 10 mOhm default) |
| | 0x6A | LSM6DS3TR-C IMU |
| I2C0 (SDA 3 / SCL 2), 400 kHz | 0x5D / 0x14 | GT911 (address not stated by Seeed) |

## Deep sleep (Seeed example)

Hold AI ~2 s; wait for the release; hold HIGH: GPIO45, 46, 47 (panel stays
powered, asleep); hold LOW: touch EN and RST, mic EN, SD EN, buzzer; GPIO4
input with pull-up as the EXT1 wake (any low), `gpio_deep_sleep_hold_en()`.
At boot: set GPIO45/46 HIGH before `gpio_hold_dis`, so the power latch
never drops. Whether releasing GPIO45 powers the board off on the battery:
to check on a unit.

## Porting

Against the X4 Pro ([hardware.md](hardware.md)) the firmware needs:

- A `Sticky` board class (`devices/boards`, `BoardId::kSticky`): buttons Up /
  Down / OK instead of Left / Right / Power + Home (FIDO2 presence and the
  page keys remapped), no frontlight, no WS2812 LED, `board` `sticky` in the
  server status and firmware list.
- Two I2C buses: the leased `i2c_bus` for the sensors bus, touch on its own.
- Clock: PCF8563 = the BM8563 driver (`bm8563_logic.h`), its first tick may
  differ (PCF8563 0.5078 s).
- Battery: a BQ27220 driver (new) instead of the CW2017; charging = GPIO9;
  GPIO39 LOW.
- Display: SSD1677 (have it) or SSD2677 (new), 3.97" at the same 800×480, so
  the 480×800 portrait UI fits; panel power on GPIO47; SPI shared with SD
  (one bus, two devices).
- microSD over SPI (`sdspi`) instead of SDMMC; card detect.
- USB: console over UART0 / CH343P only. No USB FIDO2/U2F HID, no TinyUSB
  modes, no USB card reader: FIDO2 over BLE only. Flashing: plain `idf.py
  flash` (the CH343P drives EN / IO0).
- Flash 32 MB: our own partition table (no stock one to keep); bootloader and
  app from us.
- Power: hold GPIO45/46 HIGH at boot and through sleep; wake on GPIO4.
- Extras (optional): buzzer for FIDO2 presence, IMU, SHT40, microphone.

## Sources

- [Seeed: hardware overview](https://www.seeedstudio.com/sticky/docs/en/device-guide/hardware-overview/), [ESP-IDF basics](https://www.seeedstudio.com/sticky/docs/en/device-guide/esp-basics), [Arduino peripherals](https://www.seeedstudio.com/sticky/docs/en/device-guide/arduino-peripherals)
- [OSHW-reTerminal-Sticky](https://github.com/Seeed-Projects/OSHW-reTerminal-Sticky): ESP-IDF example ([`pin_config.h`](https://github.com/Seeed-Projects/OSHW-reTerminal-Sticky/blob/main/examples/esp-idf/dashboard/main/pin_config.h), `board/board.cpp`, `devices/sticky_*.cpp`, `components/seeed_epaper`: SSD1677 / SSD2677 / UC8179 drivers), factory firmware
- [Schematic (PDF)](https://files.seeedstudio.com/wiki/reterminal_sticky/res/reTerminal_Sticky_Schematic_diagram_260609.pdf) (not yet read)
