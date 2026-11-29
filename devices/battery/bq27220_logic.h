#pragma once

// TI BQ27220 fuel gauge (reTerminal Sticky), pure: registers, decoding and the
// sense-resistor scale. Standard commands are 16-bit little-endian words; a
// Control() subcommand is written to 0x00 and answered in MACData (0x40) about
// 15 ms later. The gauge runs on its own (CEDV, set up by the board's maker):
// we only read it.

#include <cstddef>
#include <cstdint>

namespace battery::bq27220 {

inline constexpr uint8_t kAddress = 0x55;

// Standard commands.
inline constexpr uint8_t kRegControl = 0x00;
inline constexpr uint8_t kRegTemperature = 0x06;     // 0.1 K
inline constexpr uint8_t kRegVoltage = 0x08;         // mV
inline constexpr uint8_t kRegBatteryStatus = 0x0A;
inline constexpr uint8_t kRegCurrent = 0x0C;         // signed, mA at the calibrated sense resistor
inline constexpr uint8_t kRegRemaining = 0x10;       // mAh
inline constexpr uint8_t kRegFullCharge = 0x12;      // mAh
inline constexpr uint8_t kRegAverageCurrent = 0x14;  // signed
inline constexpr uint8_t kRegTimeToEmpty = 0x16;     // min, 0xFFFF: not discharging
inline constexpr uint8_t kRegTimeToFull = 0x18;      // min, 0xFFFF: not charging
inline constexpr uint8_t kRegCycleCount = 0x2A;
inline constexpr uint8_t kRegSoc = 0x2C;             // %
inline constexpr uint8_t kRegSoh = 0x2E;             // %
inline constexpr uint8_t kRegOperationStatus = 0x3A;
inline constexpr uint8_t kRegDesignCapacity = 0x3C;  // mAh
inline constexpr uint8_t kRegMacData = 0x40;

// Control() subcommands (read-only ones).
inline constexpr uint16_t kSubDeviceNumber = 0x0001;
inline constexpr uint16_t kSubFwVersion = 0x0002;
inline constexpr uint16_t kDeviceNumber = 0x0220;
inline constexpr uint32_t kControlWaitMs = 15;

// BatteryStatus bits.
inline constexpr uint16_t kStatusDsg = 1u << 0;       // discharging
inline constexpr uint16_t kStatusBattPres = 1u << 3;  // a cell is there
inline constexpr uint16_t kStatusFc = 1u << 9;        // full charge
inline constexpr uint16_t kStatusFd = 1u << 15;       // full discharge

// OperationStatus bits.
inline constexpr uint16_t kOpInitComp = 1u << 5;  // initialisation done
inline constexpr uint16_t kOpCfgUpdate = 1u << 10;

// The gauge's calibration assumes this sense resistor (TI's default); a board
// with another (the Sticky's R46: 100 mOhm) reads current and charge that
// many times too high unless the maker calibrated it.
inline constexpr uint16_t kDefaultSenseMilliohm = 10;

constexpr uint16_t Word(uint8_t lo, uint8_t hi) {
    return static_cast<uint16_t>(lo | (hi << 8));
}

// The registers we read, in one place for the snapshot and the dump.
inline constexpr uint8_t kSnapshotRegs[] = {
    kRegTemperature, kRegVoltage,    kRegBatteryStatus, kRegCurrent,         kRegRemaining,
    kRegFullCharge,  kRegAverageCurrent, kRegTimeToEmpty, kRegTimeToFull,    kRegCycleCount,
    kRegSoc,         kRegSoh,        kRegOperationStatus, kRegDesignCapacity,
};
inline constexpr size_t kSnapshotCount = sizeof(kSnapshotRegs) / sizeof(kSnapshotRegs[0]);

// Raw words of one read, indexed as kSnapshotRegs.
struct Snapshot {
    uint16_t words[kSnapshotCount] = {};

    constexpr uint16_t Get(uint8_t reg) const {
        for (size_t i = 0; i < kSnapshotCount; ++i) {
            if (kSnapshotRegs[i] == reg) {
                return words[i];
            }
        }
        return 0;
    }
};

// A current or charge read on a board whose sense resistor differs from the
// gauge's calibration: raw * calibrated / actual (rounded toward zero).
constexpr int32_t Scale(int32_t raw, uint16_t sense_milliohm) {
    if (sense_milliohm == 0 || sense_milliohm == kDefaultSenseMilliohm) {
        return raw;
    }
    return raw * kDefaultSenseMilliohm / sense_milliohm;
}

// 0.1 K -> 0.1 degC.
constexpr int32_t TenthsCelsius(uint16_t tenths_kelvin) {
    return static_cast<int32_t>(tenths_kelvin) - 2732;
}

constexpr bool SocValid(uint16_t soc) { return soc <= 100; }
// A Li-ion cell, or the gauge's 0 before it measured.
constexpr bool VoltagePlausible(uint16_t mv) { return mv >= 2500 && mv <= 4600; }

// A snapshot worth showing: a cell, a believable voltage and level, init done.
constexpr bool Usable(const Snapshot &s) {
    return (s.Get(kRegBatteryStatus) & kStatusBattPres) != 0 &&
           VoltagePlausible(s.Get(kRegVoltage)) && SocValid(s.Get(kRegSoc)) &&
           (s.Get(kRegOperationStatus) & kOpInitComp) != 0;
}

// SEC bits of OperationStatus: 3 sealed, 2 unsealed, 1 full access.
constexpr const char *Security(uint16_t operation_status) {
    switch ((operation_status >> 1) & 0x3) {
        case 3: return "sealed";
        case 2: return "unsealed";
        case 1: return "full access";
        default: return "unknown";
    }
}

// Tenths of a percent from the capacities (finer than SoC); SoC when the
// full charge is unknown.
constexpr uint16_t PermilleLevel(uint16_t remaining, uint16_t full, uint16_t soc) {
    if (full == 0 || remaining > full) {
        return static_cast<uint16_t>(soc > 100 ? 1000 : soc * 10);
    }
    return static_cast<uint16_t>(static_cast<uint32_t>(remaining) * 1000 / full);
}

}  // namespace battery::bq27220
