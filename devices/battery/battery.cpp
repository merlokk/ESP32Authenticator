#include "battery.h"

#include <cinttypes>
#include <cstdio>
#include <initializer_list>

#include "board.h"
#include "board_devices.h"
#include "bq27220_logic.h"
#include "cw2017_logic.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

namespace battery {

namespace {

namespace cw = cw2017;
namespace bq = bq27220;

constexpr const char *TAG = "battery";

// VERSION .. SOC_ALERT in one read: a consistent snapshot.
constexpr size_t kStatusSize = cw::kRegSocAlert + 1;

bool gauge_found = false;
bool gauge_ready = false;
cw::Action last_action = cw::Action::kNone;
esp_err_t last_error = ESP_OK;
uint16_t bq_fw = 0;  // BQ27220 firmware version (Control 0x0002)

void Sleep(uint32_t ms) { vTaskDelay(pdMS_TO_TICKS(ms)); }

bool IsBq27220() { return boards::kBoard.battery == boards::BatteryType::kBq27220; }

uint8_t GaugeAddress() { return IsBq27220() ? bq::kAddress : cw::kAddress; }

// --- CW2017 (X4 Pro)

esp_err_t ReadStatus(i2cbus::Lease &lease, uint8_t (&regs)[kStatusSize]) {
    return lease.ReadRegister(cw::kAddress, cw::kRegVersion, regs, sizeof regs);
}

// Byte by byte, as the stock firmware does: a profile is never judged (or
// rewritten) on a block transfer the chip might not auto-increment.
esp_err_t ReadProfile(i2cbus::Lease &lease, uint8_t (&profile)[cw::kBatinfoSize]) {
    for (size_t i = 0; i < cw::kBatinfoSize; ++i) {
        const esp_err_t err = lease.ReadRegister(
            cw::kAddress, static_cast<uint8_t>(cw::kRegBatinfo + i), &profile[i], 1);
        if (err != ESP_OK) {
            return err;
        }
    }
    return ESP_OK;
}

esp_err_t WriteProfile(i2cbus::Lease &lease) {
    for (size_t i = 0; i < cw::kBatinfoSize; ++i) {
        const esp_err_t err = lease.WriteRegister(
            cw::kAddress, static_cast<uint8_t>(cw::kRegBatinfo + i), cw::kBatinfo[i]);
        if (err != ESP_OK) {
            return err;
        }
    }
    return lease.WriteRegister(cw::kAddress, cw::kRegSocAlert, cw::kUpdateFlag);
}

// One lease for the whole sequence (60 ms): nobody talks to the gauge mid-reset.
esp_err_t SoftReset() {
    auto lease = boards::I2c().Acquire();
    if (!lease) {
        return ESP_ERR_TIMEOUT;
    }
    for (const uint8_t mode : {cw::kModeDefault, cw::kModeRestart, cw::kModeNormal}) {
        const esp_err_t err = lease.WriteRegister(cw::kAddress, cw::kRegMode, mode);
        if (err != ESP_OK) {
            return err;
        }
        Sleep(cw::kResetStepMs);
    }
    return ESP_OK;
}

// One register under a short lease: the bus is free between the polls.
bool Poll(uint8_t reg, uint8_t *value) {
    auto lease = boards::I2c().Acquire();
    return lease && lease.ReadRegister(cw::kAddress, reg, value, 1) == ESP_OK;
}

esp_err_t WaitUntilRunning() {
    uint8_t value = 0;
    int i = 0;
    for (; i < cw::kVersionPolls; ++i) {
        if (Poll(cw::kRegVersion, &value) && cw::VersionRunning(value)) {
            break;
        }
        Sleep(cw::kVersionPollMs);
    }
    if (i == cw::kVersionPolls) {
        return ESP_ERR_TIMEOUT;
    }
    for (i = 0; i < cw::kSocPolls; ++i) {
        if (Poll(cw::kRegSoc, &value) && cw::SocValid(value)) {
            return ESP_OK;
        }
        Sleep(cw::kSocPollMs);
    }
    return ESP_ERR_TIMEOUT;
}

// Read, decide and (when needed) load the profile under one lease, then reset
// and wait with the bus free.
esp_err_t InitCw2017() {
    gauge_ready = false;
    {
        auto lease = boards::I2c().Acquire();
        if (!lease) {
            return boards::I2c().Ready() ? ESP_ERR_TIMEOUT : ESP_ERR_INVALID_STATE;
        }
        if (!gauge_found) {
            if (lease.Probe(cw::kAddress) != ESP_OK) {
                return ESP_ERR_NOT_FOUND;
            }
            gauge_found = true;
        }
        uint8_t regs[kStatusSize] = {};
        uint8_t profile[cw::kBatinfoSize] = {};
        esp_err_t err = ReadStatus(lease, regs);
        if (err == ESP_OK) {
            err = ReadProfile(lease, profile);
        }
        if (err != ESP_OK) {
            return err;
        }
        last_action = cw::Decide(regs[cw::kRegMode], regs[cw::kRegVersion], regs[cw::kRegSoc],
                                 cw::ProfileMatches(regs[cw::kRegSocAlert], profile));
        if (last_action == cw::Action::kUpload) {
            ESP_LOGW(TAG, "gauge holds another profile: loading ours");
            err = WriteProfile(lease);
            if (err != ESP_OK) {
                return err;
            }
        }
    }
    if (last_action != cw::Action::kNone) {
        Sleep(cw::kResetStepMs);
        esp_err_t err = SoftReset();
        if (err == ESP_OK) {
            err = WaitUntilRunning();
        }
        if (err != ESP_OK) {
            return err;
        }
    }
    gauge_ready = true;
    return ESP_OK;
}

esp_err_t ReadCw2017(Reading *out) {
    uint8_t regs[kStatusSize] = {};
    {
        auto lease = boards::I2c().Acquire();
        if (!lease) {
            return ESP_ERR_TIMEOUT;
        }
        const esp_err_t err = ReadStatus(lease, regs);
        if (err != ESP_OK) {
            return err;
        }
    }
    if (regs[cw::kRegMode] != cw::kModeNormal || !cw::VersionRunning(regs[cw::kRegVersion]) ||
        !cw::SocValid(regs[cw::kRegSoc])) {
        return ESP_ERR_INVALID_STATE;
    }
    out->millivolts = cw::VcellMillivolts(regs[cw::kRegVcell], regs[cw::kRegVcell + 1]);
    out->percent = regs[cw::kRegSoc];
    out->fraction = regs[cw::kRegSocFrac];
    return ESP_OK;
}

// --- BQ27220 (Sticky): read only, the gauge runs on the maker's setup

esp_err_t BqWord(i2cbus::Lease &lease, uint8_t reg, uint16_t *out) {
    uint8_t b[2] = {};
    const esp_err_t err = lease.ReadRegister(bq::kAddress, reg, b, sizeof b);
    *out = bq::Word(b[0], b[1]);
    return err;
}

// Control(sub): the subcommand to 0x00, the answer in MACData ~15 ms later
// (the lease held: nobody else talks to the gauge in between).
esp_err_t BqControl(i2cbus::Lease &lease, uint16_t sub, uint16_t *out) {
    const uint8_t w[3] = {bq::kRegControl, static_cast<uint8_t>(sub & 0xFF),
                          static_cast<uint8_t>(sub >> 8)};
    esp_err_t err = lease.Write(bq::kAddress, w, sizeof w);
    if (err != ESP_OK) {
        return err;
    }
    Sleep(bq::kControlWaitMs);
    return BqWord(lease, bq::kRegMacData, out);
}

esp_err_t BqSnapshot(bq::Snapshot *s) {
    auto lease = boards::I2c().Acquire();
    if (!lease) {
        return ESP_ERR_TIMEOUT;
    }
    for (size_t i = 0; i < bq::kSnapshotCount; ++i) {
        const esp_err_t err = BqWord(lease, bq::kSnapshotRegs[i], &s->words[i]);
        if (err != ESP_OK) {
            return err;
        }
    }
    return ESP_OK;
}

esp_err_t InitBq27220() {
    gauge_ready = false;
    auto lease = boards::I2c().Acquire();
    if (!lease) {
        return boards::I2c().Ready() ? ESP_ERR_TIMEOUT : ESP_ERR_INVALID_STATE;
    }
    if (lease.Probe(bq::kAddress) != ESP_OK) {
        return ESP_ERR_NOT_FOUND;
    }
    gauge_found = true;
    uint16_t device = 0;
    esp_err_t err = BqControl(lease, bq::kSubDeviceNumber, &device);
    if (err != ESP_OK) {
        return err;
    }
    if (device != bq::kDeviceNumber) {
        ESP_LOGE(TAG, "0x%02x answers device 0x%04x, not a BQ27220", bq::kAddress, device);
        return ESP_ERR_INVALID_RESPONSE;
    }
    err = BqControl(lease, bq::kSubFwVersion, &bq_fw);
    if (err != ESP_OK) {
        return err;
    }
    gauge_ready = true;
    return ESP_OK;
}

int32_t Scaled(uint16_t raw, bool is_signed) {
    const int32_t v = is_signed ? static_cast<int32_t>(static_cast<int16_t>(raw)) : raw;
    return bq::Scale(v, boards::kBoard.gauge_sense_milliohm);
}

esp_err_t ReadBq27220(Reading *out) {
    bq::Snapshot s;
    const esp_err_t err = BqSnapshot(&s);
    if (err != ESP_OK) {
        return err;
    }
    if (!bq::Usable(s)) {
        return ESP_ERR_INVALID_STATE;
    }
    const uint16_t soc = s.Get(bq::kRegSoc);
    const uint16_t permille =
        bq::PermilleLevel(s.Get(bq::kRegRemaining), s.Get(bq::kRegFullCharge), soc);
    out->millivolts = s.Get(bq::kRegVoltage);
    out->percent = static_cast<uint8_t>(soc);
    // Tenths from the capacities, only when they agree with SoC.
    out->fraction =
        permille / 10 == soc ? static_cast<uint8_t>((permille % 10) * 256 / 10) : uint8_t{0};
    return ESP_OK;
}

void PrintMinutes(const char *label, uint16_t minutes) {
    if (minutes == 0xFFFF) {
        return;  // not discharging / not charging
    }
    printf("%-10s %u h %02u min\n", label, minutes / 60u, minutes % 60u);
}

void PrintBq27220() {
    bq::Snapshot s;
    const esp_err_t err = BqSnapshot(&s);
    if (err != ESP_OK) {
        printf("reading    %s (try `battery init`)\n", esp_err_to_name(err));
        return;
    }
    const uint16_t status = s.Get(bq::kRegBatteryStatus);
    const uint16_t op = s.Get(bq::kRegOperationStatus);
    if (!bq::Usable(s)) {
        printf("reading    not yet (status 0x%04x, operation 0x%04x)\n", status, op);
        return;
    }
    const uint16_t soc = s.Get(bq::kRegSoc);
    const uint16_t permille =
        bq::PermilleLevel(s.Get(bq::kRegRemaining), s.Get(bq::kRegFullCharge), soc);
    printf("voltage    %u mV\n", s.Get(bq::kRegVoltage));
    printf("level      %u %% (capacities: %u.%u %%), health %u %%\n", soc, permille / 10u,
           permille % 10u, s.Get(bq::kRegSoh));
    printf("current    %" PRId32 " mA now, %" PRId32 " mA average (+ charging)\n",
           Scaled(s.Get(bq::kRegCurrent), true), Scaled(s.Get(bq::kRegAverageCurrent), true));
    printf("charge     %" PRId32 " of %" PRId32 " mAh (design %" PRId32 " mAh), %u cycles\n",
           Scaled(s.Get(bq::kRegRemaining), false), Scaled(s.Get(bq::kRegFullCharge), false),
           Scaled(s.Get(bq::kRegDesignCapacity), false), s.Get(bq::kRegCycleCount));
    const int32_t t = bq::TenthsCelsius(s.Get(bq::kRegTemperature));
    printf("temp       %s%" PRId32 ".%" PRId32 " C\n", t < 0 ? "-" : "", (t < 0 ? -t : t) / 10,
           (t < 0 ? -t : t) % 10);
    printf("state      %s%s%s\n", (status & bq::kStatusDsg) != 0 ? "discharging" : "not discharging",
           (status & bq::kStatusFc) != 0 ? ", full" : "",
           (status & bq::kStatusFd) != 0 ? ", empty" : "");
    PrintMinutes("to empty", s.Get(bq::kRegTimeToEmpty));
    PrintMinutes("to full", s.Get(bq::kRegTimeToFull));
}

void LogReading() {
    Reading r;
    if (Read(&r) == ESP_OK) {
        ESP_LOGI(TAG, "%s: %u mV, %u %%%s", Name(boards::kBoard.battery),
                 static_cast<unsigned>(r.millivolts), static_cast<unsigned>(r.percent),
                 ChargeState() == Charge::kCharging ? ", charging" : "");
    }
}

}  // namespace

esp_err_t Init() {
    const boards::PowerPins &pp = boards::kBoard.power_pins;
    const int8_t stat = pp.charger_status;
    if (stat != boards::kNoPin) {
        // A push-pull STAT (X4 Pro): no pull; an open-drain one: pulled up.
        gpio_config_t io = {};
        io.pin_bit_mask = 1ULL << stat;
        io.mode = GPIO_MODE_INPUT;
        io.pull_up_en = pp.charger_status_active_low ? GPIO_PULLUP_ENABLE : GPIO_PULLUP_DISABLE;
        io.pull_down_en = GPIO_PULLDOWN_DISABLE;
        io.intr_type = GPIO_INTR_DISABLE;
        gpio_config(&io);
    }
    if (pp.usb_present != boards::kNoPin) {
        // VBUS / 2 through 5.1 k / 5.1 k: driven both ways, no pull.
        const auto vbus = static_cast<gpio_num_t>(pp.usb_present);
        gpio_reset_pin(vbus);
        gpio_set_direction(vbus, GPIO_MODE_INPUT);
        gpio_set_pull_mode(vbus, GPIO_FLOATING);
    }
    if (boards::kBoard.battery == boards::BatteryType::kNone) {
        return ESP_OK;
    }
    return Reinit();
}

esp_err_t Reinit() {
    if (boards::kBoard.battery == boards::BatteryType::kNone) {
        return ESP_ERR_NOT_SUPPORTED;
    }
    last_error = IsBq27220() ? InitBq27220() : InitCw2017();
    if (last_error != ESP_OK) {
        ESP_LOGE(TAG, "%s: %s", Name(boards::kBoard.battery), esp_err_to_name(last_error));
        return last_error;
    }
    if (!IsBq27220() && last_action != cw::Action::kNone) {
        ESP_LOGI(TAG, "gauge: %s done", cw::Name(last_action));
    }
    LogReading();
    return ESP_OK;
}

bool GaugeReady() { return gauge_ready; }

esp_err_t Read(Reading *out) {
    if (!gauge_ready) {
        return ESP_ERR_INVALID_STATE;
    }
    return IsBq27220() ? ReadBq27220(out) : ReadCw2017(out);
}

Charge ChargeState() {
    const int8_t stat = boards::kBoard.power_pins.charger_status;
    if (stat == boards::kNoPin) {
        return Charge::kUnknown;
    }
    const bool high = gpio_get_level(static_cast<gpio_num_t>(stat)) != 0;
    return high != boards::kBoard.power_pins.charger_status_active_low ? Charge::kCharging
                                                                       : Charge::kNotCharging;
}

Usb UsbPower() {
    const int8_t pin = boards::kBoard.power_pins.usb_present;
    if (pin == boards::kNoPin) {
        return Usb::kUnknown;
    }
    return gpio_get_level(static_cast<gpio_num_t>(pin)) != 0 ? Usb::kPresent : Usb::kAbsent;
}

int Level() {
    Reading r;
    return Read(&r) == ESP_OK ? r.percent : -1;
}

void PrintInfo() {
    const boards::Board &b = boards::kBoard;
    if (b.battery == boards::BatteryType::kNone) {
        printf("gauge      none on this board\n");
    } else if (!gauge_ready) {
        printf("gauge      %s at 0x%02x: %s\n", Name(b.battery), GaugeAddress(),
               esp_err_to_name(last_error != ESP_OK ? last_error : ESP_ERR_INVALID_STATE));
    } else if (IsBq27220()) {
        printf("gauge      %s at 0x%02x, firmware 0x%04x, sense %u mOhm%s\n", Name(b.battery),
               bq::kAddress, bq_fw,
               b.gauge_sense_milliohm != 0 ? b.gauge_sense_milliohm : bq::kDefaultSenseMilliohm,
               b.gauge_sense_milliohm != 0 && b.gauge_sense_milliohm != bq::kDefaultSenseMilliohm
                   ? " (current and charge scaled)"
                   : "");
        PrintBq27220();
    } else {
        printf("gauge      %s at 0x%02x, profile ok (init: %s)\n", Name(b.battery), cw::kAddress,
               cw::Name(last_action));
        Reading r;
        const esp_err_t err = Read(&r);
        if (err != ESP_OK) {
            printf("reading    %s (try `battery init`)\n", esp_err_to_name(err));
        } else {
            printf("voltage    %u mV\n", static_cast<unsigned>(r.millivolts));
            printf("level      %u.%u %%\n", static_cast<unsigned>(r.percent),
                   static_cast<unsigned>(r.fraction * 10 / 256));
        }
    }
    switch (ChargeState()) {
        case Charge::kUnknown:
            printf("charging   unknown (no STAT line)\n");
            break;
        case Charge::kCharging:
            printf("charging   yes (GPIO%d %s)\n", b.power_pins.charger_status,
                   b.power_pins.charger_status_active_low ? "low" : "high");
            break;
        case Charge::kNotCharging:
            printf("charging   no (GPIO%d %s: no charger, or full)\n", b.power_pins.charger_status,
                   b.power_pins.charger_status_active_low ? "high" : "low");
            break;
    }
    if (UsbPower() != Usb::kUnknown) {
        printf("usb power  %s (GPIO%d)\n", UsbPower() == Usb::kPresent ? "yes" : "no",
               b.power_pins.usb_present);
    }
}

void PrintRegs() {
    if (!gauge_found) {
        printf("no gauge\n");
        return;
    }
    if (IsBq27220()) {
        bq::Snapshot s;
        const esp_err_t err = BqSnapshot(&s);
        if (err != ESP_OK) {
            printf("read: %s\n", esp_err_to_name(err));
            return;
        }
        for (size_t i = 0; i < bq::kSnapshotCount; ++i) {
            printf("0x%02x: 0x%04x (%u)\n", bq::kSnapshotRegs[i], s.words[i], s.words[i]);
        }
        printf("security   %s\n", bq::Security(s.Get(bq::kRegOperationStatus)));
        return;
    }
    uint8_t regs[16] = {};
    uint8_t profile[cw::kBatinfoSize] = {};
    esp_err_t err = ESP_ERR_TIMEOUT;
    if (auto lease = boards::I2c().Acquire()) {
        err = lease.ReadRegister(cw::kAddress, 0x00, regs, sizeof regs);
        if (err == ESP_OK) {
            err = ReadProfile(lease, profile);
        }
    }
    if (err != ESP_OK) {
        printf("read: %s\n", esp_err_to_name(err));
        return;
    }
    printf("0x00:");
    for (const uint8_t v : regs) {
        printf(" %02x", v);
    }
    printf("\n");
    for (size_t i = 0; i < cw::kBatinfoSize; i += 16) {
        printf("0x%02x:", static_cast<unsigned>(cw::kRegBatinfo + i));
        for (size_t j = i; j < i + 16; ++j) {
            printf(" %02x", profile[j]);
        }
        printf("\n");
    }
    printf("profile    %s\n", cw::ProfileMatches(regs[cw::kRegSocAlert], profile)
                                  ? "ours (update flag set)"
                                  : "not ours");
}

}  // namespace battery
