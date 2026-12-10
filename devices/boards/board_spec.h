#pragma once

// What a board has and where it is wired: pure data (no driver headers), so the
// pin rules are host-tested and checked at compile time. Each board is a class
// deriving from Board (dev_board.h, x4_pro.h, sticky.h); devices/config.h picks
// one.
// GPIO numbers are int8_t, kNoPin when the line does not exist.

#include <cstddef>
#include <cstdint>

namespace boards {

inline constexpr int8_t kNoPin = -1;

enum class HwClockType : uint8_t {
    kNone,    // no battery-backed RTC: the timer clock (lost at power-off)
    kBm8563,   // PCF8563-compatible, I2C 0x51 (X4 Pro)
    kPcf8563,  // I2C 0x51, the same driver; its first tick after a write: 0.5078 s
};

enum class DisplayType : uint8_t {
    kNone,
    kEink800x480,  // X4 Pro: SSD1677 / UC8179 / UC8279; Sticky: SSD1677 / SSD2677
};

enum class TouchType : uint8_t {
    kNone,
    kGt911,  // I2C 0x5D (alt 0x14)
};

enum class LedType : uint8_t {
    kNone,
    kWs2812,  // one addressable RGB LED
};

enum class BatteryType : uint8_t {
    kNone,
    kCw2017,   // fuel gauge, I2C 0x63 (X4 Pro)
    kBq27220,  // fuel gauge, I2C 0x55 (Sticky)
};

enum class SdBus : uint8_t {
    kSdmmc,  // 1-bit SDMMC on its own pins
    kSpi,    // SPI, on the display's SCK / MOSI when there is one (spi_bus)
};

// Logical buttons. On the dev board the BOOT button is Left (FIDO2 user
// presence on every board); on the Sticky Up is Left and Down is Right.
// kHome is no GPIO: the touch controller's capacitive key (has_home_key).
enum class ButtonId : uint8_t { kLeft, kRight, kPower, kHome };
inline constexpr size_t kButtonCount = 3;  // on GPIOs: Left, Right, Power
inline constexpr size_t kKeyCount = 4;     // and Home

struct ButtonPin {
    int8_t gpio = kNoPin;
    bool active_low = true;  // pressed = 0, internal pull-up
};

struct I2cPins {
    int8_t scl = kNoPin;
    int8_t sda = kNoPin;
};

struct DisplayPins {  // write-only SPI + control lines
    int8_t mosi = kNoPin;
    int8_t sclk = kNoPin;
    int8_t cs = kNoPin;
    int8_t dc = kNoPin;
    int8_t reset = kNoPin;
    int8_t busy = kNoPin;
    int8_t power_enable = kNoPin;  // active-high
};

struct TouchPins {
    int8_t reset = kNoPin;
    int8_t interrupt = kNoPin;
    int8_t power_enable = kNoPin;
    bool power_active_high = false;
    // The sensor's axes against the portrait screen (ui::TouchToScreen):
    // the X4 Pro's as they are; the Sticky's Y mirrored (y 0 at the bottom).
    bool flip_x = false;
    bool flip_y = false;
};

struct SdPins {
    SdBus bus = SdBus::kSdmmc;
    int8_t clk = kNoPin;     // SPI: SCK
    int8_t cmd = kNoPin;     // SPI: MOSI
    int8_t d0 = kNoPin;      // SPI: MISO
    int8_t cs = kNoPin;      // SPI only (DAT3)
    int8_t detect = kNoPin;  // input, low = card in (internal pull-up)
    int8_t power_enable = kNoPin;
    bool power_active_high = false;
};

struct LedPins {
    int8_t data = kNoPin;
};

struct FrontlightPins {  // PWM, active-high
    int8_t cool = kNoPin;
    int8_t warm = kNoPin;
};

struct PowerPins {
    int8_t peripheral_rail = kNoPin;  // drive high before touch/SD
    int8_t charger_status = kNoPin;   // input: charging at the active level
    // Low = charging: an open-drain STAT, read with the internal pull-up.
    bool charger_status_active_low = false;
    int8_t usb_present = kNoPin;     // input, high = USB 5 V present
    int8_t charger_enable = kNoPin;  // output, active-low: driven low (charge)
    // A power latch (D flip-flop): hold = D, lock = its clock. Kept on: hold
    // high, then a rising edge on lock; off: hold low, an edge.
    int8_t power_hold = kNoPin;
    int8_t power_lock = kNoPin;
};

inline constexpr ButtonPin kNoButton{};

class Board {
public:
    const char *name = "";
    // The board's id for the server (status, firmware list): [a-z0-9], 1..16.
    const char *id = "";

    HwClockType hw_clock = HwClockType::kNone;
    DisplayType display = DisplayType::kNone;
    TouchType touch = TouchType::kNone;
    LedType led = LedType::kNone;
    BatteryType battery = BatteryType::kNone;
    bool has_sd_card = false;
    bool has_frontlight = false;
    // The touch controller's capacitive key (Home); needs the GT911.
    bool has_home_key = false;
    // The chip's USB (GPIO19/20) on the connector: the console, FIDO2 over USB
    // HID, the card reader. Without it the console is UART0 (sdkconfig).
    bool has_native_usb = true;
    // The fuel gauge's sense resistor when its calibration assumes another
    // (BQ27220: TI's 10 mOhm); 0: read as the gauge reports.
    uint16_t gauge_sense_milliohm = 0;

    // The BLE name when config.json `ble.name` is empty (1..29 bytes: the
    // scan response).
    const char *ble_name = "ESP32 Auth";

    // CrossPoint's board tag, kept in the image (boards::Init): its SD and USB
    // DFU updates refuse an image tagged for another board (nullptr: none).
    const char *crosspoint_tag = nullptr;

    // Store files (fido.bin, vault.bin) live on the SD card when the board has
    // one, else on SPIFFS (80 KB, shared with the stock data on the X4 Pro;
    // a save needs room for a second copy).
    // FIDO2 credentials in fido.bin (the next one gets KEY_STORE_FULL); the
    // RAM log is ~1 KB per credential.
    uint16_t fido_max_credentials = 10;
    // Password records in vault.bin; ~1.2 KB of PSRAM each, up to ~400 B in
    // the file (typically ~150).
    uint16_t max_records = 50;
    // FIDO2 authenticatorReset only within this many seconds after the core
    // starts (boot or PIN unlock); 0: any time. CTAP: 10 s on an authenticator
    // without a display.
    uint16_t fido_reset_window_s = 10;

    ButtonPin buttons[kButtonCount] = {};
    I2cPins i2c;
    // The touch panel's own bus; none: it is on `i2c`.
    I2cPins touch_i2c;
    DisplayPins display_pins;
    TouchPins touch_pins;
    SdPins sd_pins;
    LedPins led_pins;
    FrontlightPins frontlight_pins;
    PowerPins power_pins;
    // A buzzer driven by a square wave (Sticky: a magnetic transducer behind
    // a FET), active high.
    int8_t buzzer_pin = kNoPin;

    constexpr const ButtonPin &Button(ButtonId which) const {
        return static_cast<size_t>(which) < kButtonCount ? buttons[static_cast<size_t>(which)]
                                                      : kNoButton;
    }
    constexpr bool HasHomeKey() const { return has_home_key; }
    constexpr bool TouchHasOwnBus() const { return touch_i2c.scl != kNoPin; }
    constexpr bool HasButton(ButtonId which) const { return Button(which).gpio != kNoPin; }
    constexpr bool NeedsI2c() const {
        return hw_clock != HwClockType::kNone || battery != BatteryType::kNone ||
               (touch != TouchType::kNone && !TouchHasOwnBus());
    }

protected:
    constexpr Board() = default;
};

// --- Pin rules ------------------------------------------------------------------

// ESP32-S3: GPIO 0..21 and 26..48 exist. 19/20 are the native USB (console),
// 26..32 the SPI flash, 33..37 the octal PSRAM (8 MB, every board here).
constexpr bool UsableGpio(int8_t gpio) {
    if (gpio < 0 || gpio > 48 || (gpio >= 22 && gpio <= 25)) {
        return false;
    }
    return gpio != 19 && gpio != 20 && !(gpio >= 26 && gpio <= 37);
}

// LionKey lists at most 128 credentials of a site and 128 sites
// (ctap.h: getAssertion, credential management): more could not all be listed.
inline constexpr uint16_t kMaxFidoCredentials = 128;
inline constexpr uint16_t kMaxRecords = 1000;
inline constexpr uint16_t kMaxFidoResetWindowS = 3600;

// nullptr when the board is consistent, else what is wrong.
// The scan response holds the name: 31 bytes - length - type.
inline constexpr size_t kMaxBleName = 29;

// An SPI SD card may share SCK and MOSI with the display (one SPI bus).
constexpr bool SharedSpiLine(const Board &b, int8_t sd_line, int8_t display_line) {
    return b.sd_pins.bus == SdBus::kSpi && b.display != DisplayType::kNone &&
           sd_line != kNoPin && sd_line == display_line;
}

// The SD card on the display's SPI bus: mounted after the panel's probe (it
// bit-bangs the shared lines), and the panel holds the bus per CS pulse.
constexpr bool SdSharesDisplayBus(const Board &b) {
    return b.has_sd_card && SharedSpiLine(b, b.sd_pins.clk, b.display_pins.sclk) &&
           SharedSpiLine(b, b.sd_pins.cmd, b.display_pins.mosi);
}

// The one SPI bus (SPI2, spi_bus): the display's lines, with the SD card's
// MISO when the card shares them; an SPI card alone: its own lines.
struct SpiBusPins {
    int8_t mosi = kNoPin;
    int8_t sclk = kNoPin;
    int8_t miso = kNoPin;
};
constexpr SpiBusPins SpiBus(const Board &b) {
    if (b.display != DisplayType::kNone) {
        return {b.display_pins.mosi, b.display_pins.sclk,
                SdSharesDisplayBus(b) ? b.sd_pins.d0 : kNoPin};
    }
    if (b.has_sd_card && b.sd_pins.bus == SdBus::kSpi) {
        return {b.sd_pins.cmd, b.sd_pins.clk, b.sd_pins.d0};
    }
    return {};
}

constexpr bool IdOk(const char *id) {
    if (id == nullptr || id[0] == '\0') {
        return false;
    }
    for (size_t i = 0; id[i] != '\0'; ++i) {
        const char c = id[i];
        if (i >= 16 || !((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))) {
            return false;
        }
    }
    return true;
}

constexpr const char *CheckPins(const Board &b) {
    // Shared SPI lines are counted once (as the display's).
    const int8_t sd_clk =
        SharedSpiLine(b, b.sd_pins.clk, b.display_pins.sclk) ? kNoPin : b.sd_pins.clk;
    const int8_t sd_cmd =
        SharedSpiLine(b, b.sd_pins.cmd, b.display_pins.mosi) ? kNoPin : b.sd_pins.cmd;
    const int8_t pins[] = {
        b.buttons[0].gpio,          b.buttons[1].gpio,       b.buttons[2].gpio,
        b.i2c.scl,                  b.i2c.sda,               b.display_pins.mosi,
        b.display_pins.sclk,        b.display_pins.cs,       b.display_pins.dc,
        b.display_pins.reset,       b.display_pins.busy,     b.touch_pins.reset,
        b.touch_pins.interrupt,     b.touch_pins.power_enable, sd_clk,
        sd_cmd,                     b.sd_pins.d0,            b.sd_pins.power_enable,
        b.led_pins.data,            b.frontlight_pins.cool,  b.frontlight_pins.warm,
        b.power_pins.peripheral_rail, b.power_pins.charger_status,
        b.display_pins.power_enable, b.touch_i2c.scl,        b.touch_i2c.sda,
        b.sd_pins.cs,               b.sd_pins.detect,        b.power_pins.usb_present,
        b.power_pins.charger_enable, b.power_pins.power_hold, b.power_pins.power_lock,
        b.buzzer_pin,
    };
    const size_t n = sizeof(pins) / sizeof(pins[0]);
    for (size_t i = 0; i < n; ++i) {
        if (pins[i] == kNoPin) {
            continue;
        }
        if (!UsableGpio(pins[i])) {
            return "a pin is not a usable GPIO (missing, USB, flash or PSRAM)";
        }
        for (size_t j = i + 1; j < n; ++j) {
            if (pins[j] == pins[i]) {
                return "two lines share a GPIO";
            }
        }
    }
    if (b.fido_max_credentials < 1 || b.fido_max_credentials > kMaxFidoCredentials) {
        return "fido_max_credentials out of 1..128";
    }
    if (b.max_records < 1 || b.max_records > kMaxRecords) {
        return "max_records out of 1..1000";
    }
    if (b.fido_reset_window_s > kMaxFidoResetWindowS) {
        return "fido_reset_window_s out of 0..3600";
    }
    if (b.name == nullptr || b.name[0] == '\0') {
        return "no name";
    }
    if (!IdOk(b.id)) {
        return "id not 1..16 of [a-z0-9]";
    }
    size_t ble_name_length = 0;
    while (b.ble_name != nullptr && b.ble_name[ble_name_length] != '\0') {
        ++ble_name_length;
    }
    if (ble_name_length < 1 || ble_name_length > kMaxBleName) {
        return "ble_name out of 1..29 bytes";
    }
    if (!b.HasButton(ButtonId::kLeft)) {
        return "no Left button (FIDO2 user presence)";
    }
    if (b.NeedsI2c() && (b.i2c.scl == kNoPin || b.i2c.sda == kNoPin)) {
        return "an I2C device without the I2C pins";
    }
    if (b.display != DisplayType::kNone &&
        (b.display_pins.mosi == kNoPin || b.display_pins.sclk == kNoPin ||
         b.display_pins.cs == kNoPin || b.display_pins.dc == kNoPin ||
         b.display_pins.reset == kNoPin || b.display_pins.busy == kNoPin)) {
        return "a display without its pins";
    }
    if (b.touch != TouchType::kNone &&
        (b.touch_pins.reset == kNoPin || b.touch_pins.interrupt == kNoPin)) {
        return "a touch panel without its pins";
    }
    if ((b.touch_i2c.scl == kNoPin) != (b.touch_i2c.sda == kNoPin)) {
        return "the touch bus with one line";
    }
    if (b.has_home_key && b.touch != TouchType::kGt911) {
        return "a Home key without the GT911";
    }
    if (b.has_sd_card &&
        (b.sd_pins.clk == kNoPin || b.sd_pins.cmd == kNoPin || b.sd_pins.d0 == kNoPin ||
         (b.sd_pins.bus == SdBus::kSpi && b.sd_pins.cs == kNoPin))) {
        return "an SD card without its pins";
    }
    // One SPI host for both: an SPI card next to a display is on its bus.
    if (b.has_sd_card && b.sd_pins.bus == SdBus::kSpi && b.display != DisplayType::kNone &&
        !SdSharesDisplayBus(b)) {
        return "an SPI SD card off the display's SCK / MOSI";
    }
    if ((b.power_pins.power_hold == kNoPin) != (b.power_pins.power_lock == kNoPin)) {
        return "a power latch with one line";
    }
    if (b.led != LedType::kNone && b.led_pins.data == kNoPin) {
        return "an LED without its pin";
    }
    if (b.has_frontlight &&
        (b.frontlight_pins.cool == kNoPin || b.frontlight_pins.warm == kNoPin)) {
        return "a frontlight without its pins";
    }
    return nullptr;
}

// --- Names, for the console and the web -----------------------------------------

constexpr const char *Name(HwClockType t) {
    return t == HwClockType::kBm8563    ? "BM8563"
           : t == HwClockType::kPcf8563 ? "PCF8563"
                                        : "none";
}
constexpr const char *Name(DisplayType t) {
    return t == DisplayType::kEink800x480 ? "e-ink 800x480" : "none";
}
constexpr const char *Name(TouchType t) { return t == TouchType::kGt911 ? "GT911" : "none"; }
constexpr const char *Name(LedType t) { return t == LedType::kWs2812 ? "WS2812" : "none"; }
constexpr const char *Name(BatteryType t) {
    return t == BatteryType::kCw2017    ? "CW2017"
           : t == BatteryType::kBq27220 ? "BQ27220"
                                        : "none";
}
constexpr const char *Name(SdBus t) { return t == SdBus::kSpi ? "SPI" : "SDMMC 1-bit"; }
constexpr const char *Name(ButtonId id) {
    return id == ButtonId::kLeft    ? "left"
           : id == ButtonId::kRight ? "right"
           : id == ButtonId::kPower ? "power"
                                    : "home";
}

}  // namespace boards
