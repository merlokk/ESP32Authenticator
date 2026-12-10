// boards: every board class is consistent, and the pin rules catch the
// mistakes they exist for (shared GPIO, USB/flash/PSRAM pins, a device
// without its pins). The selected board is also checked at compile time.

#include "board.h"
#include "unity.h"

using boards::Board;
using boards::ButtonId;

namespace {

constexpr boards::DevBoard kDev;
constexpr boards::X4Pro kX4;
constexpr boards::Sticky kSticky;

// A test board built from the dev board.
class Edited : public Board {
public:
    constexpr Edited() { *static_cast<Board *>(this) = kDev; }
};

// A test board built from the Sticky.
class EditedSticky : public Board {
public:
    constexpr EditedSticky() { *static_cast<Board *>(this) = kSticky; }
};

void test_boards_are_consistent(void) {
    TEST_ASSERT_NULL(boards::CheckPins(kDev));
    TEST_ASSERT_NULL(boards::CheckPins(kX4));
    TEST_ASSERT_NULL(boards::CheckPins(kSticky));
    TEST_ASSERT_NULL(boards::CheckPins(boards::kBoard));
}

void test_boards_dev_board(void) {
    TEST_ASSERT_TRUE(kDev.hw_clock == boards::HwClockType::kNone);
    TEST_ASSERT_TRUE(kDev.display == boards::DisplayType::kNone);
    TEST_ASSERT_TRUE(kDev.led == boards::LedType::kWs2812);
    TEST_ASSERT_EQUAL_INT(48, kDev.led_pins.data);
    TEST_ASSERT_EQUAL_INT(0, kDev.Button(ButtonId::kLeft).gpio);
    TEST_ASSERT_FALSE(kDev.HasButton(ButtonId::kRight));
    TEST_ASSERT_FALSE(kDev.has_sd_card);
    TEST_ASSERT_FALSE(kDev.NeedsI2c());
    TEST_ASSERT_EQUAL_UINT16(20, kDev.fido_max_credentials);
    TEST_ASSERT_EQUAL_UINT16(10, kDev.fido_reset_window_s);
}

void test_boards_x4_pro(void) {
    TEST_ASSERT_TRUE(kX4.hw_clock == boards::HwClockType::kBm8563);
    TEST_ASSERT_TRUE(kX4.touch == boards::TouchType::kGt911);
    TEST_ASSERT_TRUE(kX4.led == boards::LedType::kNone);
    TEST_ASSERT_TRUE(kX4.has_sd_card);
    TEST_ASSERT_EQUAL_INT(0, kX4.Button(ButtonId::kLeft).gpio);
    TEST_ASSERT_EQUAL_INT(7, kX4.Button(ButtonId::kRight).gpio);
    TEST_ASSERT_EQUAL_INT(3, kX4.Button(ButtonId::kPower).gpio);
    TEST_ASSERT_EQUAL_INT(38, kX4.i2c.scl);
    TEST_ASSERT_EQUAL_INT(39, kX4.i2c.sda);
    TEST_ASSERT_EQUAL_UINT16(0, kX4.fido_reset_window_s);  // a display: no window
    // The SD card: below LionKey's 128-entry lists.
    TEST_ASSERT_EQUAL_UINT16(125, kX4.fido_max_credentials);
    TEST_ASSERT_TRUE(kX4.fido_max_credentials <= boards::kMaxFidoCredentials);
    TEST_ASSERT_TRUE(kX4.HasHomeKey());
    TEST_ASSERT_FALSE(kX4.TouchHasOwnBus());
    TEST_ASSERT_TRUE(kX4.NeedsI2c());
    TEST_ASSERT_FALSE(kX4.touch_pins.power_active_high);  // active low
    TEST_ASSERT_FALSE(kX4.sd_pins.power_active_high);
    TEST_ASSERT_TRUE(kX4.sd_pins.bus == boards::SdBus::kSdmmc);
    TEST_ASSERT_FALSE(kX4.power_pins.charger_status_active_low);  // high = charging
    TEST_ASSERT_EQUAL_STRING("x4pro", kX4.id);
    TEST_ASSERT_EQUAL_STRING("dev", kDev.id);
}

void test_boards_sticky(void) {
    TEST_ASSERT_EQUAL_STRING("sticky", kSticky.id);
    TEST_ASSERT_EQUAL_STRING("ESP32 Auth Sticky", kSticky.ble_name);
    TEST_ASSERT_TRUE(kSticky.hw_clock == boards::HwClockType::kPcf8563);
    TEST_ASSERT_TRUE(kSticky.battery == boards::BatteryType::kBq27220);
    TEST_ASSERT_TRUE(kSticky.touch == boards::TouchType::kGt911);
    TEST_ASSERT_FALSE(kSticky.HasHomeKey());  // a GT911 without the key
    TEST_ASSERT_FALSE(kSticky.has_frontlight);
    TEST_ASSERT_TRUE(kSticky.led == boards::LedType::kNone);
    // Up = Left (FIDO2 presence), Down = Right, Power switches it on.
    TEST_ASSERT_EQUAL_INT(5, kSticky.Button(ButtonId::kLeft).gpio);
    TEST_ASSERT_EQUAL_INT(6, kSticky.Button(ButtonId::kRight).gpio);
    TEST_ASSERT_EQUAL_INT(4, kSticky.Button(ButtonId::kPower).gpio);
    // Sensors on I2C1, the GT911 on its own bus.
    TEST_ASSERT_EQUAL_INT(0, kSticky.i2c.scl);
    TEST_ASSERT_EQUAL_INT(1, kSticky.i2c.sda);
    TEST_ASSERT_TRUE(kSticky.TouchHasOwnBus());
    TEST_ASSERT_EQUAL_INT(2, kSticky.touch_i2c.scl);
    TEST_ASSERT_EQUAL_INT(3, kSticky.touch_i2c.sda);
    TEST_ASSERT_TRUE(kSticky.touch_pins.power_active_high);
    // The SD card on the display's SPI bus.
    TEST_ASSERT_TRUE(kSticky.sd_pins.bus == boards::SdBus::kSpi);
    TEST_ASSERT_EQUAL_INT(kSticky.display_pins.sclk, kSticky.sd_pins.clk);
    TEST_ASSERT_EQUAL_INT(kSticky.display_pins.mosi, kSticky.sd_pins.cmd);
    TEST_ASSERT_EQUAL_INT(8, kSticky.sd_pins.cs);
    // One bus: the panel's lines and the card's MISO; mounted after the panel.
    TEST_ASSERT_TRUE(boards::SdSharesDisplayBus(kSticky));
    TEST_ASSERT_TRUE(kSticky.touch_pins.flip_y);  // measured: y 0 at the bottom
    TEST_ASSERT_FALSE(kSticky.touch_pins.flip_x);
    TEST_ASSERT_FALSE(kX4.touch_pins.flip_x);
    TEST_ASSERT_FALSE(kX4.touch_pins.flip_y);
    TEST_ASSERT_EQUAL_INT(14, boards::SpiBus(kSticky).mosi);
    TEST_ASSERT_EQUAL_INT(13, boards::SpiBus(kSticky).sclk);
    TEST_ASSERT_EQUAL_INT(12, boards::SpiBus(kSticky).miso);
    TEST_ASSERT_FALSE(boards::SdSharesDisplayBus(kX4));  // SDMMC on its own pins
    TEST_ASSERT_EQUAL_INT(kX4.display_pins.mosi, boards::SpiBus(kX4).mosi);
    TEST_ASSERT_EQUAL_INT(boards::kNoPin, boards::SpiBus(kX4).miso);
    TEST_ASSERT_EQUAL_INT(boards::kNoPin, boards::SpiBus(kDev).mosi);  // no SPI device
    TEST_ASSERT_TRUE(kSticky.sd_pins.power_active_high);
    TEST_ASSERT_EQUAL_INT(47, kSticky.display_pins.power_enable);
    // Charging = GPIO40 low (BQ25616 STAT); GPIO9 is USB present.
    TEST_ASSERT_EQUAL_INT(40, kSticky.power_pins.charger_status);
    TEST_ASSERT_TRUE(kSticky.power_pins.charger_status_active_low);
    TEST_ASSERT_EQUAL_INT(9, kSticky.power_pins.usb_present);
    TEST_ASSERT_EQUAL_INT(39, kSticky.power_pins.charger_enable);
    TEST_ASSERT_EQUAL_INT(45, kSticky.power_pins.power_hold);
    TEST_ASSERT_EQUAL_INT(46, kSticky.power_pins.power_lock);
    TEST_ASSERT_EQUAL_UINT16(100, kSticky.gauge_sense_milliohm);  // R46
    TEST_ASSERT_FALSE(kSticky.has_native_usb);
    TEST_ASSERT_EQUAL_UINT16(0, kX4.gauge_sense_milliohm);
    TEST_ASSERT_TRUE(kX4.has_native_usb);
    TEST_ASSERT_EQUAL_UINT16(0, kSticky.fido_reset_window_s);
    TEST_ASSERT_TRUE(kSticky.fido_max_credentials <= boards::kMaxFidoCredentials);
}

void test_boards_spi_sd_shares_only_sck_mosi(void) {
    EditedSticky sdmmc;  // SDMMC on the display lines: a conflict
    sdmmc.sd_pins.bus = boards::SdBus::kSdmmc;
    TEST_ASSERT_NOT_NULL(boards::CheckPins(sdmmc));
    EditedSticky no_cs;
    no_cs.sd_pins.cs = boards::kNoPin;
    TEST_ASSERT_NOT_NULL(boards::CheckPins(no_cs));
    EditedSticky miso_on_dc;
    miso_on_dc.sd_pins.d0 = miso_on_dc.display_pins.dc;
    TEST_ASSERT_NOT_NULL(boards::CheckPins(miso_on_dc));
    EditedSticky own_clock;  // one SPI host: the card on the panel's SCK too
    own_clock.sd_pins.clk = 38;
    TEST_ASSERT_EQUAL_STRING("an SPI SD card off the display's SCK / MOSI",
                             boards::CheckPins(own_clock));
    EditedSticky no_display;  // nothing to share with
    no_display.display = boards::DisplayType::kNone;
    TEST_ASSERT_NOT_NULL(boards::CheckPins(no_display));
}

void test_boards_sticky_rules(void) {
    EditedSticky half_latch;
    half_latch.power_pins.power_lock = boards::kNoPin;
    TEST_ASSERT_NOT_NULL(boards::CheckPins(half_latch));
    EditedSticky half_touch_bus;
    half_touch_bus.touch_i2c.sda = boards::kNoPin;
    TEST_ASSERT_NOT_NULL(boards::CheckPins(half_touch_bus));
    EditedSticky home_without_touch;
    home_without_touch.has_home_key = true;
    home_without_touch.touch = boards::TouchType::kNone;
    TEST_ASSERT_NOT_NULL(boards::CheckPins(home_without_touch));
    EditedSticky latch_on_a_button;
    latch_on_a_button.power_pins.power_hold = 5;  // Up
    TEST_ASSERT_NOT_NULL(boards::CheckPins(latch_on_a_button));

    TEST_ASSERT_TRUE(boards::IdOk("sticky"));
    TEST_ASSERT_TRUE(boards::IdOk("x4pro"));
    TEST_ASSERT_FALSE(boards::IdOk(""));
    TEST_ASSERT_FALSE(boards::IdOk("X4Pro"));
    TEST_ASSERT_FALSE(boards::IdOk("x4-pro"));
    TEST_ASSERT_FALSE(boards::IdOk("a23456789012345678"));
    EditedSticky no_id;
    no_id.id = "";
    TEST_ASSERT_NOT_NULL(boards::CheckPins(no_id));

    TEST_ASSERT_EQUAL_STRING("PCF8563", boards::Name(boards::HwClockType::kPcf8563));
    TEST_ASSERT_EQUAL_STRING("BQ27220", boards::Name(boards::BatteryType::kBq27220));
    TEST_ASSERT_EQUAL_STRING("SPI", boards::Name(boards::SdBus::kSpi));
}

void test_boards_usable_gpios(void) {
    TEST_ASSERT_TRUE(boards::UsableGpio(0));
    TEST_ASSERT_TRUE(boards::UsableGpio(21));
    TEST_ASSERT_TRUE(boards::UsableGpio(38));
    TEST_ASSERT_TRUE(boards::UsableGpio(48));
    TEST_ASSERT_FALSE(boards::UsableGpio(-1));
    TEST_ASSERT_FALSE(boards::UsableGpio(19));  // USB D-
    TEST_ASSERT_FALSE(boards::UsableGpio(20));  // USB D+
    TEST_ASSERT_FALSE(boards::UsableGpio(22));  // no such pin
    TEST_ASSERT_FALSE(boards::UsableGpio(27));  // flash
    TEST_ASSERT_FALSE(boards::UsableGpio(35));  // octal PSRAM
    TEST_ASSERT_FALSE(boards::UsableGpio(49));
}

void test_boards_catch_a_shared_pin(void) {
    Edited b;
    b.led_pins.data = 0;  // the BOOT button's
    TEST_ASSERT_NOT_NULL(boards::CheckPins(b));
}

void test_boards_catch_a_reserved_pin(void) {
    Edited b;
    b.led_pins.data = 36;
    TEST_ASSERT_NOT_NULL(boards::CheckPins(b));
}

void test_boards_catch_a_device_without_pins(void) {
    Edited no_led;
    no_led.led_pins.data = boards::kNoPin;
    TEST_ASSERT_NOT_NULL(boards::CheckPins(no_led));

    Edited rtc_without_i2c;
    rtc_without_i2c.hw_clock = boards::HwClockType::kBm8563;
    TEST_ASSERT_NOT_NULL(boards::CheckPins(rtc_without_i2c));

    Edited sd_without_pins;
    sd_without_pins.has_sd_card = true;
    TEST_ASSERT_NOT_NULL(boards::CheckPins(sd_without_pins));

    Edited no_ble_name;
    no_ble_name.ble_name = "";
    TEST_ASSERT_NOT_NULL(boards::CheckPins(no_ble_name));
    Edited long_ble_name;
    long_ble_name.ble_name = "a name of thirty bytes, too lo";
    TEST_ASSERT_NOT_NULL(boards::CheckPins(long_ble_name));
    Edited longest_ble_name;
    longest_ble_name.ble_name = "a name of 29 bytes, just fits";
    TEST_ASSERT_NULL(boards::CheckPins(longest_ble_name));
    TEST_ASSERT_EQUAL_STRING("ESP32 Auth", kDev.ble_name);
    TEST_ASSERT_EQUAL_STRING("ESP32 Auth X4Pro", kX4.ble_name);

    Edited no_fido;
    no_fido.fido_max_credentials = 0;
    TEST_ASSERT_NOT_NULL(boards::CheckPins(no_fido));
    Edited too_many_fido;
    too_many_fido.fido_max_credentials = boards::kMaxFidoCredentials + 1;
    TEST_ASSERT_NOT_NULL(boards::CheckPins(too_many_fido));
    Edited no_records;
    no_records.max_records = 0;
    TEST_ASSERT_NOT_NULL(boards::CheckPins(no_records));
    Edited too_many_records;
    too_many_records.max_records = boards::kMaxRecords + 1;
    TEST_ASSERT_NOT_NULL(boards::CheckPins(too_many_records));
    Edited long_reset_window;
    long_reset_window.fido_reset_window_s = boards::kMaxFidoResetWindowS + 1;
    TEST_ASSERT_NOT_NULL(boards::CheckPins(long_reset_window));
    Edited no_reset_window;
    no_reset_window.fido_reset_window_s = 0;  // any time
    TEST_ASSERT_NULL(boards::CheckPins(no_reset_window));

    Edited no_presence_button;
    no_presence_button.buttons[0].gpio = boards::kNoPin;
    TEST_ASSERT_NOT_NULL(boards::CheckPins(no_presence_button));
}

}  // namespace

void RegisterBoardTests(void) {
    RUN_TEST(test_boards_are_consistent);
    RUN_TEST(test_boards_dev_board);
    RUN_TEST(test_boards_x4_pro);
    RUN_TEST(test_boards_sticky);
    RUN_TEST(test_boards_spi_sd_shares_only_sck_mosi);
    RUN_TEST(test_boards_sticky_rules);
    RUN_TEST(test_boards_usable_gpios);
    RUN_TEST(test_boards_catch_a_shared_pin);
    RUN_TEST(test_boards_catch_a_reserved_pin);
    RUN_TEST(test_boards_catch_a_device_without_pins);
}
