#pragma once

// The selected board's devices (board.h says which exist and where). Only
// carries out what the board class says.

#include "board.h"
#include "buttons.h"
#include "clock.h"
#include "esp_err.h"
#include "i2c_bus.h"

namespace boards {

// The power latch first (on battery the board stays on only once it is set),
// the LED (red: the firmware is booting), the peripheral rail, the charger and
// the I2C buses, then the clock (a hardware RTC when the board has one and a driver
// exists, else the timer clock), which seeds the system clock. First thing in
// app_main.
esp_err_t Init();

// The board has a power latch (Sticky): CutPower can switch it off.
bool HasPowerLatch();

// The latch cleared (hold low, a rising edge): the 3.3 V rail drops once
// Power is up, on the battery; on USB power it stays and this returns.
void CutPower();

// app_main is done: the LED goes to "ready" (green, breathing, idle ceiling).
void BootDone();

// Keys going to the host: the LED glows blue until 1 s after the last call.
void LedTyping();

// What FIDO2 waits for from the user, shown on the LED until kNone: a press
// (yellow blink), a long hold (yellow fast blink), the hold in progress
// (yellow solid).
enum class UserWait : uint8_t { kNone, kTouch, kLongTouch, kLongTouchHeld };
void LedWaitingForUser(UserWait what);

// LED brightness ceilings in percent (config.json `led`); no-op without an LED.
void SetLedBrightness(uint8_t percent, uint8_t idle_percent);

// The board's I2C bus (RTC, touch, fuel gauge); not Ready() on a board
// without I2C devices.
i2cbus::Bus &I2c();

// The touch panel's bus: its own on a board that has one (Sticky), else I2c().
i2cbus::Bus &TouchI2c();

// The clock that carries UTC across reboots. Valid before Init() too (timer).
rtc::Clock &Clock();

// The board's button; Present() false when the board has none.
buttons::Button Button(ButtonId id);

// Name, features and pins (console `board`).
void PrintInfo();

// `[clock]` section of `hwinfo`: the board's clock, its value, the system clock.
void PrintClock();

}  // namespace boards
