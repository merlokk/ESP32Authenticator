#pragma once

// Settings (x4-design.md), as on a phone: the frontlight on top (on / off,
// brightness, warmth), then a row per page (its summary on the right); a page
// lists "label  value" lines and may have one button. The device fills the
// texts (ui::SettingsHooks::describe: "label\tvalue\n" lines). Pure
// (host-tested).

#include <cstddef>
#include <cstdint>

namespace ui::settings {

enum class Page : uint8_t {
    kMain,
    kWifi,
    kBluetooth,
    kDisplay,  // the frontlight's timers, the wallpaper, refreshes, the touch
    kSecurity,
    kTime,
    kAbout,
    kWifiScan,      // Wi-Fi's "Add a network": the ones nearby
    kWifiPassword,  // a network's password, on the keyboard
    kBlePair,       // Bluetooth's "Pair a new host": the window, the passkey
    kTouch,         // Display: the touch's calibration, five crosses
    kDisplayChoice, // Display: one setting's choices
    kTimeSync,      // Date & time: how often to sync
    kTimeRegion,    // Date & time: the zone's region
    kTimeZone,      // Date & time: the region's cities
    kTimeSet,       // Date & time: the time by hand
    kSecurityLock,  // Security: the lock after wrong PINs
    kSecurityPin,   // Security: a PIN typed (change it, the wipe PIN)
    kWeb,           // Wi-Fi: the web site
    kWebMode,       // Web site: when it runs
    kWebLogin,      // Web site: the login on the keyboard
    kFido,          // Security: FIDO2 / U2F (its state, the keys, reset)
    kBleName,       // Bluetooth: the name on the keyboard
    kWifiMore,      // Wi-Fi: mode and access point
    kWifiChoice,    // Wi-Fi > Mode and access point: one setting's choices
    kWifiText,      // Wi-Fi > Mode and access point: a typed field
    kWifiStatic,    // Wi-Fi: a saved network's IP address
    kWifiStaticText,  // Wi-Fi > IP address: a typed address
    kWifiHidden,    // Wi-Fi > Add a network: one not broadcast (its name, its password)
    kServer,        // the authentication server: registered, connected, the code
    kServerEmail,   // Server > Register: the e-mail on the keyboard
    kServerConfig,  // Server > Configure: how often the status and the sync go
    kServerSync,    // Server > Sync: the stores against the server's, what waits
    kServerSyncPin, // Server > Sync: the PIN of the server's copy, on the keyboard
    kServerSyncPick,  // Server > Sync: which of several stores on the server is taken
    kServerFirmware,  // Server > Firmware: the server's releases, newest first
    kHelp,            // the "?" in Settings' title: what the buttons do
    kUsb,             // the USB port's mode
    kPower,           // the battery, power off after, power in sleep, Power off
    kUsbChoice,       // USB: the mode's choices
    kPowerChoice,     // Power: one setting's choices
    kSecurityChoice,  // Security: one setting's choices (PIN after sleep)
    kServerConfigChoice,  // Server > Configure: the status's or the sync's interval
};

// Where a page's back arrow goes.
constexpr Page Parent(Page p) {
    return p == Page::kWifiScan || p == Page::kWifiMore || p == Page::kWifiStatic ||
                   p == Page::kWeb
               ? Page::kWifi
           : p == Page::kWifiChoice || p == Page::kWifiText ? Page::kWifiMore
           : p == Page::kWifiStaticText ? Page::kWifiStatic
           : p == Page::kWifiHidden   ? Page::kWifiScan
           : p == Page::kWifiPassword ? Page::kWifiScan
           : p == Page::kBlePair || p == Page::kBleName ? Page::kBluetooth
           : p == Page::kDisplayChoice || p == Page::kTouch ? Page::kDisplay
           : p == Page::kUsbChoice                         ? Page::kUsb
           : p == Page::kPowerChoice                       ? Page::kPower
           : p == Page::kSecurityChoice                    ? Page::kSecurity
           : p == Page::kServerConfigChoice                ? Page::kServerConfig
           : p == Page::kTimeSync || p == Page::kTimeRegion || p == Page::kTimeSet ? Page::kTime
           : p == Page::kTimeZone ? Page::kTimeRegion
           : p == Page::kSecurityLock || p == Page::kSecurityPin ? Page::kSecurity
           : p == Page::kWebMode || p == Page::kWebLogin ? Page::kWeb
           : p == Page::kFido ? Page::kSecurity
           : p == Page::kServerEmail || p == Page::kServerConfig || p == Page::kServerSync ||
                   p == Page::kServerFirmware
               ? Page::kServer
           : p == Page::kServerSyncPin || p == Page::kServerSyncPick ? Page::kServerSync
                                                                    : Page::kMain;
}

// The main page's rows, all of them; a board shows those it has (MainFor).
inline constexpr Page kRows[] = {Page::kWifi,  Page::kBluetooth, Page::kServer,
                                 Page::kSecurity, Page::kUsb,   Page::kDisplay,
                                 Page::kPower, Page::kTime,      Page::kAbout};
inline constexpr uint8_t kRowCount = sizeof kRows / sizeof kRows[0];
inline constexpr uint8_t kRowsUnderLight = 7;  // the first page's under the frontlight block
inline constexpr uint8_t kRowsAlone = 9;       // the same without it

// What the board has (boards::Board): no frontlight, no frontlight block or
// light timers; no native USB, no USB row (its modes need it).
struct Features {
    bool frontlight = true;
    bool usb = true;
};

constexpr bool Shown(Page p, const Features &f) { return p != Page::kUsb || f.usb; }

// The main page's rows for a board, in one or two pages (Left / Right or the
// bar under them): row[begin(page) .. end(page)).
struct MainRows {
    Page row[kRowCount] = {};
    uint8_t count = 0;
    uint8_t first_page = 0;  // the rows on page 0

    constexpr uint8_t pages() const { return count > first_page ? 2 : 1; }
    constexpr uint8_t begin(uint8_t page) const { return page == 0 ? 0 : first_page; }
    constexpr uint8_t end(uint8_t page) const {
        return page == 0 && count > first_page ? first_page : count;
    }
};

constexpr MainRows MainFor(const Features &f) {
    MainRows m;
    for (const Page p : kRows) {
        if (Shown(p, f)) {
            m.row[m.count++] = p;
        }
    }
    m.first_page = f.frontlight ? kRowsUnderLight : kRowsAlone;
    return m;
}

// The Power page's line about the Power button.
constexpr const char *PowerButtonHelp(const Features &f) {
    return f.frontlight ? "The Power button: twice, the frontlight; three times, off and locked "
                          "(the PIN at the wake); held, off."
                        : "The Power button: three times, off and locked (the PIN at the "
                          "wake); held, off.";
}

// The choice pages (one setting's choices, display_view.h).
constexpr bool IsChoice(Page p) {
    return p == Page::kDisplayChoice || p == Page::kUsbChoice || p == Page::kPowerChoice ||
           p == Page::kSecurityChoice;
}

constexpr const char *Title(Page p) {
    switch (p) {
        case Page::kMain: return "Settings";
        case Page::kWifi: return "Wi-Fi";
        case Page::kBluetooth: return "Bluetooth";
        case Page::kDisplay: return "Display";
        case Page::kSecurity: return "Security";
        case Page::kTime: return "Date & time";
        case Page::kAbout: return "About";
        case Page::kWifiScan: return "Add a network";
        case Page::kWifiPassword: return "Password";
        case Page::kBlePair: return "Pair a new host";
        case Page::kTouch: return "Touchscreen";
        case Page::kDisplayChoice: return "Display";
        case Page::kTimeSync: return "Sync";
        case Page::kTimeRegion: return "Time zone";
        case Page::kTimeZone: return "Time zone";
        case Page::kTimeSet: return "Set the time";
        case Page::kSecurityLock: return "Lock after wrong PINs";
        case Page::kSecurityPin: return "PIN";
        case Page::kWeb: return "Web site";
        case Page::kWebMode: return "Web site";
        case Page::kWebLogin: return "Login";
        case Page::kFido: return "FIDO2 / U2F";
        case Page::kBleName: return "Name";
        case Page::kWifiMore: return "Mode and access point";
        case Page::kWifiChoice: return "Wi-Fi";
        case Page::kWifiText: return "Wi-Fi";
        case Page::kWifiStatic: return "IP address";
        case Page::kWifiStaticText: return "IP address";
        case Page::kWifiHidden: return "Other network";
        case Page::kServer: return "Server";
        case Page::kServerEmail: return "E-mail";
        case Page::kServerConfig: return "Configure";
        case Page::kServerSync: return "Sync";
        case Page::kServerSyncPin: return "The copy's PIN";
        case Page::kServerSyncPick: return "Which copy?";
        case Page::kServerFirmware: return "Firmware";
        case Page::kHelp: return "Help";
        case Page::kUsb: return "USB";
        case Page::kPower: return "Power";
        case Page::kUsbChoice: return "USB";
        case Page::kPowerChoice: return "Power";
        case Page::kSecurityChoice: return "Security";
        case Page::kServerConfigChoice: return "Configure";
    }
    return "";
}

// A page's button.
enum class Action : uint8_t {
    kNone,
    kPowerOff,  // Power
    kLockNow,   // Security
    kSyncTime,  // Date & time
    kRestart,   // About (asked first: the vault locks)
    kFidoReset, // FIDO2 / U2F (held: every key and its PIN erased)
    kServerRegister,  // Server (asked first: a new key, then the e-mail)
    kServerStatus,    // Server > Configure: the status now
    kServerSync,      // Server > Sync: the sync now
    kServerFirmware,  // Server > Firmware: the releases looked at again
    kSdInstall,       // About > Firmware from SD (held): /sdcard/firmware.bin, ours
    kSdInstallOther,  // the same, another firmware (CrossPoint) as shown
};

constexpr Action PageAction(Page p) {
    return p == Page::kPower      ? Action::kPowerOff
           : p == Page::kSecurity ? Action::kLockNow
           : p == Page::kTime     ? Action::kSyncTime
           : p == Page::kAbout    ? Action::kRestart
           : p == Page::kFido     ? Action::kFidoReset
           : p == Page::kServer   ? Action::kServerRegister
           : p == Page::kServerConfig ? Action::kServerStatus
           : p == Page::kServerSync   ? Action::kServerSync
           : p == Page::kServerFirmware ? Action::kServerFirmware
                                  : Action::kNone;
}

constexpr const char *ActionText(Action a) {
    return a == Action::kPowerOff  ? "Power off"
           : a == Action::kLockNow ? "Lock now"
           : a == Action::kSyncTime ? "Sync the time now"
           : a == Action::kRestart  ? "Restart"
           : a == Action::kFidoReset ? "Reset FIDO2"
           : a == Action::kServerRegister ? "Register"
           : a == Action::kServerStatus   ? "Send the status now"
           : a == Action::kServerSync     ? "Sync now"
           : a == Action::kServerFirmware ? "Check the server"
                                    : "";
}

// About > Firmware from SD: /sdcard/firmware.bin as the device read it (its
// head checked; the rest while it is written). No Wi-Fi or console needed.
struct SdFirmware {
    enum class State : uint8_t { kNoCard, kNone, kRefused, kOk };
    State state;
    bool foreign;   // another firmware (CrossPoint): installed only when asked
    bool running;   // the same as the running one
    char version[33];
    char built[34];  // date and time
    char project[33];
    char why[48];    // kRefused: the check's verdict
};

// The row's text.
constexpr const char *SdFirmwareSummary(const SdFirmware &f) {
    return f.state == SdFirmware::State::kNoCard ? "no card"
           : f.state == SdFirmware::State::kNone ? "none"
           : f.state == SdFirmware::State::kRefused ? "refused"
           : f.running                             ? "the running one"
           : f.foreign                             ? f.project
                                                   : f.version;
}

// Line `index` of "label\tvalue\n" lines into `label` / `value` (cut to
// their sizes; a line without a tab: all label). False past the last line.
constexpr bool Line(const char *text, uint8_t index, char *label, size_t label_size, char *value,
                    size_t value_size) {
    for (; index > 0 && *text != '\0'; ++text) {
        if (*text == '\n') {
            --index;
        }
    }
    if (*text == '\0') {
        return false;
    }
    size_t n = 0;
    for (; *text != '\0' && *text != '\n' && *text != '\t'; ++text) {
        if (n + 1 < label_size) {
            label[n++] = *text;
        }
    }
    label[n] = '\0';
    n = 0;
    if (*text == '\t') {
        for (++text; *text != '\0' && *text != '\n'; ++text) {
            if (n + 1 < value_size) {
                value[n++] = *text;
            }
        }
    }
    value[n] = '\0';
    return true;
}

// Server > Register's e-mail: 3..64 printable ASCII, no spaces, one '@' with
// something on both sides (config::ValidEmail, not empty).
inline constexpr size_t kEmailSize = 65;  // config::kEmailSize

constexpr bool EmailOk(const char *email) {
    size_t n = 0;
    size_t at = 0;
    size_t ats = 0;
    for (; email[n] != '\0'; ++n) {
        if (email[n] <= ' ' || email[n] > '~') {
            return false;
        }
        if (email[n] == '@') {
            at = n;
            ++ats;
        }
    }
    return n >= 3 && n < kEmailSize && ats == 1 && at > 0 && at + 1 < n;
}

// Server > Configure: the status report's and the sync's interval
// (config.json server.statusMinutes / syncMinutes, config::kStatusMinutes).
struct StatusChoice {
    uint8_t minutes;
    const char *label;
};
inline constexpr StatusChoice kStatusChoices[] = {{0, "Never"},
                                                  {1, "Every minute"},
                                                  {10, "Every 10 min"},
                                                  {30, "Every 30 min"},
                                                  {60, "Every hour"}};
// The choice page's taps: a status choice is its row, a sync choice this plus it.
inline constexpr int kSyncChoiceBase = 10;
inline constexpr uint8_t kStatusChoiceCount = sizeof kStatusChoices / sizeof kStatusChoices[0];

// Its row in kStatusChoices; -1: none.
constexpr int StatusChoiceIndex(uint8_t minutes) {
    for (uint8_t i = 0; i < kStatusChoiceCount; ++i) {
        if (kStatusChoices[i].minutes == minutes) {
            return i;
        }
    }
    return -1;
}

// The Configure row's value on the Server page: "status every 10 min",
// "status never".
constexpr const char *StatusSummary(uint8_t minutes) {
    return minutes == 0    ? "status never"
           : minutes == 1  ? "status every min"
           : minutes == 10 ? "status every 10 min"
           : minutes == 30 ? "status every 30 min"
           : minutes == 60 ? "status every hour"
                           : "status";
}

// Server > Sync: which stores wait for a person (ServerHooks::sync_waits):
// bit 2i a conflict, bit 2i+1 the server's copy's PIN asked; i 0 the
// passwords, 1 the passkeys.
inline constexpr uint8_t kSyncStores = 2;
constexpr bool SyncConflict(uint8_t waits, uint8_t store) { return (waits >> (2 * store)) & 1; }
constexpr bool SyncPinAsked(uint8_t waits, uint8_t store) {
    return (waits >> (2 * store + 1)) & 1;
}
constexpr const char *SyncStoreTitle(uint8_t store) {
    return store == 0 ? "Passwords" : "Passkeys";
}
// The Sync page's taps: store * 2 + 0 keep this device's copy, + 1 take the
// server's (or type its PIN).
constexpr int SyncTap(uint8_t store, bool take) { return store * 2 + (take ? 1 : 0); }

// Sync > Which copy?: one of the account's stores a conflict can take
// (ServerHooks::sync_choices), the newest sync first.
struct SyncChoice {
    uint32_t version;
    char at[17];      // when it reached the server (UTC), "" unknown
    char by[9];       // the device that sent it: its id's first 8 characters
    bool this_device;
};
inline constexpr uint8_t kSyncChoices = 4;

// The row's mark on the right.
constexpr const char *SyncChoiceTag(const SyncChoice &c, uint8_t row) {
    return row == 0 ? (c.this_device ? "newest, this device" : "newest")
                    : c.this_device ? "this device" : "";
}

// Server > Firmware: a release on a row (ServerHooks::firmware), newest first.
struct FirmwareRow {
    char id[37];       // the server's
    char version[33];  // esp_app_desc_t.version
    char built[24];    // "Oct 27 2026 21:07:30"
    uint32_t size;     // bytes
    bool active;       // the one the server offers
    bool running;      // this device runs it
    bool newer;        // newer than the running one
};
inline constexpr uint8_t kFirmwareRows = 8;

// The row's mark on the right.
constexpr const char *FirmwareTag(const FirmwareRow &r) {
    return r.running ? "running" : r.newer ? (r.active ? "new, offered" : "new")
                                       : r.active ? "offered" : "";
}

// Help: what the buttons and swipes do; a line without a key is a heading.
struct HelpLine {
    const char *key;
    const char *what;
};
inline constexpr HelpLine kHelp[] = {
    {nullptr, "Power button"},
    {"x2", "the frontlight on / off"},
    {"Held", "off"},
    {"x3", "off, the PIN after the wake"},
    {nullptr, "The list, Settings"},
    {"Left / Right", "the page before / after"},
    {"Home", "page 1; closes a screen"},
    {"Swipe down", "from the top: Settings"},
    {"Swipe up", "from the bottom: keys"},
    {"Swipe right", "the password generator"},
    {nullptr, "Password generator"},
    {"Left", "a new password"},
    {"Right, Home x1", "type it"},
    {"Home x2", "back"},
    {nullptr, "FIDO2 asks"},
    {"Left, Home x1", "allow"},
    {"Right, Home x2", "reject"},
    {"Reset", "hold Left or Home 5 s"},
    {nullptr, "Dialogs"},
    {"Right, Home x2", "No, Cancel"},
    {"Yes", "held 4 s where it fills"},
};
inline constexpr uint8_t kHelpCount = sizeof kHelp / sizeof kHelp[0];

// The frontlight's sliders: brightness 1..100 (0 is 1), warmth 0..100.
constexpr uint8_t Brightness(int32_t slider) {
    return static_cast<uint8_t>(slider < 1 ? 1 : slider > 100 ? 100 : slider);
}
constexpr uint8_t Warmth(int32_t slider) {
    return static_cast<uint8_t>(slider < 0 ? 0 : slider > 100 ? 100 : slider);
}

}  // namespace ui::settings
