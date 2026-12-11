#pragma once

// The device's settings on their Settings pages (x4-design.md): USB, Display
// (and the touchscreen's row), Power (the battery first), Security (PIN after
// sleep); a row per setting with its value, a tap lists the choices (a check
// at the one in use), a tap on one keeps it. The device fills View and keeps
// a choice (ui::DisplayHooks). Pure (host-tested).

#include <cstddef>
#include <cstdint>

#include "settings_logic.h"
#include "status_logic.h"

namespace ui::display_view {

enum class Setting : uint8_t {
    kIdle,       // power.idleMinutes: off after this long idle, 0 never
    kIdleUsb,    // power.idleMinutesUsb: the same on USB power, 0 never
    kKeepPin,    // power.keepPinHours: no PIN after a sleep this short, 0 always
    kWallpaper,  // display.wallpaper: 0 grey, 1 black & white
    kHoldRail,   // power.holdRail: 1 the peripherals' power kept through a sleep
    kLightOff,     // frontlight.offMinutes: the light off after this long idle, 0 never
    kLightOffUsb,  // frontlight.offMinutesUsb: the same on USB power
    kUsb,          // usb.mode: 0 Serial/JTAG, 1 serial port, 2 serial port + FIDO2;
                   // 3 the card reader (for a while, not saved)
    kFastRefreshes,  // display.fastRefreshes: fast refreshes between full ones, 0 always full
    kFullFrom,       // display.fullFromPercent: a change this big is full, 0 never
};

inline constexpr Setting kSettings[] = {
    Setting::kLightOff, Setting::kLightOffUsb,    Setting::kIdle,     Setting::kIdleUsb,
    Setting::kKeepPin,  Setting::kWallpaper,      Setting::kHoldRail, Setting::kUsb,
    Setting::kFastRefreshes, Setting::kFullFrom};
inline constexpr uint8_t kSettingCount = sizeof kSettings / sizeof kSettings[0];

// The Settings page a setting's row is on.
constexpr settings::Page PageOf(Setting s) {
    return s == Setting::kUsb     ? settings::Page::kUsb
           : s == Setting::kKeepPin ? settings::Page::kSecurity
           : s == Setting::kIdle || s == Setting::kIdleUsb || s == Setting::kHoldRail
               ? settings::Page::kPower
               : settings::Page::kDisplay;
}

// Whether the board shows the setting's row: the light timers need the
// frontlight, the USB port's mode native USB.
constexpr bool Shown(Setting s, const settings::Features &f) {
    return s == Setting::kLightOff || s == Setting::kLightOffUsb ? f.frontlight
           : s == Setting::kUsb                                 ? f.usb
                                                                : true;
}

// The page of its choices (its back arrow: PageOf).
constexpr settings::Page ChoicePage(Setting s) {
    return PageOf(s) == settings::Page::kUsb        ? settings::Page::kUsbChoice
           : PageOf(s) == settings::Page::kSecurity ? settings::Page::kSecurityChoice
           : PageOf(s) == settings::Page::kPower    ? settings::Page::kPowerChoice
                                                    : settings::Page::kDisplayChoice;
}

// kSettings' index of a setting.
constexpr uint8_t IndexOf(Setting s) {
    for (uint8_t i = 0; i < kSettingCount; ++i) {
        if (kSettings[i] == s) {
            return i;
        }
    }
    return kSettingCount;
}

struct Option {
    uint16_t value;
    const char *label;
};

inline constexpr Option kIdle[] = {{0, "Never"},   {2, "2 min"},   {5, "5 min"},  {10, "10 min"},
                                   {15, "15 min"}, {30, "30 min"}, {60, "1 hour"}};
inline constexpr Option kKeepPin[] = {{0, "Always"},    {1, "After 1 hour"},  {4, "After 4 hours"},
                                      {8, "After 8 hours"}, {24, "After a day"}, {72, "After 3 days"},
                                      {168, "After a week"}};
inline constexpr Option kWallpaper[] = {{0, "Grey"}, {1, "Black & white"}};
inline constexpr Option kLight[] = {{0, "Never"},  {1, "1 min"},   {2, "2 min"},
                                    {5, "5 min"},  {10, "10 min"}, {30, "30 min"}};
// Off: no drain while asleep, but the PIN kept through a sleep is lost.
inline constexpr Option kHoldRail[] = {{1, "Kept"}, {0, "Off"}};
// config::UsbMode's order. Switched at once: the console moves with it.
inline constexpr Option kUsb[] = {{0, "Serial/JTAG (debug)"}, {1, "Serial port"},
                                  {2, "Serial port + FIDO2"}, {3, "SD card reader"}};
// Fast refreshes leave ghosts, a full one clears them with a flash.
inline constexpr Option kFastRefreshes[] = {{0, "Always full"}, {5, "5"},   {10, "10"},
                                            {20, "20"},          {50, "50"}, {100, "100"}};
inline constexpr Option kFullFrom[] = {{0, "Never"},  {1, "1% changed"},   {3, "3% changed"},
                                       {5, "5% changed"}, {10, "10% changed"}, {25, "25% changed"},
                                       {50, "50% changed"}};

constexpr const Option *Options(Setting s, size_t *count) {
    switch (s) {
        case Setting::kIdle:
        case Setting::kIdleUsb: *count = sizeof kIdle / sizeof kIdle[0]; return kIdle;
        case Setting::kKeepPin: *count = sizeof kKeepPin / sizeof kKeepPin[0]; return kKeepPin;
        case Setting::kWallpaper: *count = sizeof kWallpaper / sizeof kWallpaper[0]; return kWallpaper;
        case Setting::kHoldRail: *count = sizeof kHoldRail / sizeof kHoldRail[0]; return kHoldRail;
        case Setting::kLightOff:
        case Setting::kLightOffUsb: *count = sizeof kLight / sizeof kLight[0]; return kLight;
        case Setting::kUsb: *count = sizeof kUsb / sizeof kUsb[0]; return kUsb;
        case Setting::kFastRefreshes:
            *count = sizeof kFastRefreshes / sizeof kFastRefreshes[0];
            return kFastRefreshes;
        case Setting::kFullFrom: *count = sizeof kFullFrom / sizeof kFullFrom[0]; return kFullFrom;
    }
    *count = 0;
    return nullptr;
}

constexpr const char *Title(Setting s) {
    return s == Setting::kIdle       ? "Power off after"
           : s == Setting::kIdleUsb  ? "On USB, off after"
           : s == Setting::kKeepPin  ? "PIN after sleep"
           : s == Setting::kWallpaper ? "Wallpaper"
           : s == Setting::kLightOff  ? "Light off after"
           : s == Setting::kLightOffUsb ? "On USB, light off after"
           : s == Setting::kUsb         ? "USB port"
           : s == Setting::kFastRefreshes ? "Fast refreshes"
           : s == Setting::kFullFrom      ? "Full refresh from"
                                     : "Power in sleep";
}

// The choice in use; -1 when the value is none of them (set on the site).
constexpr int Index(Setting s, uint16_t value) {
    size_t n = 0;
    const Option *o = Options(s, &n);
    for (size_t i = 0; i < n; ++i) {
        if (o[i].value == value) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

// The value on its row: the choice's label, or "N min" / "after N h".
constexpr void Label(Setting s, uint16_t value, char *out, size_t size) {
    status::Text t(out, size);
    size_t n = 0;
    const Option *o = Options(s, &n);
    const int i = Index(s, value);
    if (i >= 0) {
        t.Add(o[i].label);
    } else if (s == Setting::kIdle || s == Setting::kIdleUsb || s == Setting::kLightOff ||
               s == Setting::kLightOffUsb) {
        t.Number(value).Add(" min");
    } else if (s == Setting::kKeepPin) {
        t.Add("After ").Number(value).Add(" hours");
    } else if (s == Setting::kFastRefreshes) {
        t.Number(value);
    } else if (s == Setting::kFullFrom) {
        t.Number(value).Add("% changed");
    } else {
        t.Add("?");
    }
}

// What the window shows; drawn again when it changes.
struct View {
    int8_t battery;  // percent, -1 no gauge
    bool charging;
    uint16_t value[kSettingCount];  // by kSettings
};

constexpr bool Equal(const View &a, const View &b) {
    if (a.battery != b.battery || a.charging != b.charging) {
        return false;
    }
    for (uint8_t i = 0; i < kSettingCount; ++i) {
        if (a.value[i] != b.value[i]) {
            return false;
        }
    }
    return true;
}

}  // namespace ui::display_view
