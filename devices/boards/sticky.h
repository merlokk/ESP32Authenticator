#pragma once

// Seeed reTerminal Sticky (hardware-sticky.md): pins from its schematic (Rev 01)
// and Seeed's ESP-IDF example pin_config.h. Power-up: the latch (hold high, a
// rising edge on lock) first, the charger enabled; touch, panel and SD behind
// their own power switches (active-high). Console on UART0 through a CH343P:
// GPIO19/20 carry the microphone, not USB. The SD card is SPI on the panel's
// bus (spi_bus.h).

#include "board_spec.h"

namespace boards {

class Sticky final : public Board {
public:
    constexpr Sticky() {
        name = "Seeed reTerminal Sticky";
        id = "sticky";
        ble_name = "ESP32 Auth Sticky";
        hw_clock = HwClockType::kPcf8563;
        display = DisplayType::kEink800x480;
        touch = TouchType::kGt911;
        battery = BatteryType::kBq27220;
        has_sd_card = true;
        has_native_usb = false;  // CH343P on UART0; GPIO19/20 are the microphone
        // R46 is 100 mOhm; the BQ27220 counts for TI's 10 (design capacity reads
        // 7500 for the 750 mAh cell): current and charge are 10x.
        gauge_sense_milliohm = 100;
        fido_max_credentials = 125;  // SD card, as the X4 Pro
        fido_reset_window_s = 0;    // a display: the screen asks
        max_records = 500;          // SD card

        // Up / Down / Power: 10 k pull-ups on the board. Power also switches
        // the board on (and wakes it).
        buttons[static_cast<size_t>(ButtonId::kLeft)] = {5, true};   // Up
        buttons[static_cast<size_t>(ButtonId::kRight)] = {6, true};  // Down
        buttons[static_cast<size_t>(ButtonId::kPower)] = {4, true};

        i2c = {.scl = 0, .sda = 1};        // sensors: PCF8563, BQ27220, SHT40, IMU
        touch_i2c = {.scl = 2, .sda = 3};  // GT911 alone
        display_pins = {.mosi = 14, .sclk = 13, .cs = 15, .dc = 16, .reset = 17, .busy = 18,
                        .power_enable = 47};
        // Y measured mirrored: the bottom right key reads x 370..391, y 43..88.
        touch_pins = {.reset = 41, .interrupt = 21, .power_enable = 42,
                      .power_active_high = true, .flip_y = true};
        sd_pins = {.bus = SdBus::kSpi, .clk = 13, .cmd = 14, .d0 = 12, .cs = 8, .detect = 11,
                   .power_enable = 10, .power_active_high = true};
        power_pins = {.charger_status = 40, .charger_status_active_low = true,
                      .usb_present = 9, .charger_enable = 39, .power_hold = 45,
                      .power_lock = 46};
        buzzer_pin = 48;  // FUET-5018 through a CJ2324 FET, 100 k pull-down
    }
};

}  // namespace boards
