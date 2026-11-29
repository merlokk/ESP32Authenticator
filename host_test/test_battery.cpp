// Fuel gauges: CW2017 decisions (devices/battery/cw2017_logic.h), BQ27220
// decoding (devices/battery/bq27220_logic.h).

#include <cstring>

#include "bq27220_logic.h"
#include "cw2017_logic.h"
#include "unity.h"

namespace {

namespace cw = battery::cw2017;
namespace bq = battery::bq27220;

void AssertAction(cw::Action expected, cw::Action actual) {
    TEST_ASSERT_EQUAL_INT(static_cast<int>(expected), static_cast<int>(actual));
}

void test_vcell_formula(void) {
    TEST_ASSERT_EQUAL_UINT16(0, cw::VcellMillivolts(0x00, 0x00));
    // 312.5 uV per LSB, rounded: 12800 -> 4000 mV, 1 -> 0 mV, 2 -> 1 mV.
    TEST_ASSERT_EQUAL_UINT16(4000, cw::VcellMillivolts(0x32, 0x00));
    TEST_ASSERT_EQUAL_UINT16(0, cw::VcellMillivolts(0x00, 0x01));
    TEST_ASSERT_EQUAL_UINT16(1, cw::VcellMillivolts(0x00, 0x02));
    // 14 bits: the two top bits of the high byte are not voltage.
    TEST_ASSERT_EQUAL_UINT16(cw::VcellMillivolts(0x32, 0x10), cw::VcellMillivolts(0xF2, 0x10));
    TEST_ASSERT_EQUAL_UINT16(5120, cw::VcellMillivolts(0x3F, 0xFF));
}

void test_version_running(void) {
    TEST_ASSERT_TRUE(cw::VersionRunning(0x0D));
    TEST_ASSERT_TRUE(cw::VersionRunning(0x0F));
    TEST_ASSERT_FALSE(cw::VersionRunning(0xA0));  // starting
    TEST_ASSERT_FALSE(cw::VersionRunning(0x00));
    TEST_ASSERT_FALSE(cw::VersionRunning(0xFF));
}

void test_profile_matches_needs_flag_and_bytes(void) {
    uint8_t resident[cw::kBatinfoSize];
    memcpy(resident, cw::kBatinfo, sizeof resident);
    TEST_ASSERT_TRUE(cw::ProfileMatches(cw::kUpdateFlag, resident));
    TEST_ASSERT_TRUE(cw::ProfileMatches(cw::kUpdateFlag | 0x05, resident));  // alert level kept
    TEST_ASSERT_FALSE(cw::ProfileMatches(0x00, resident));
    resident[cw::kBatinfoSize - 1] ^= 1;
    TEST_ASSERT_FALSE(cw::ProfileMatches(cw::kUpdateFlag, resident));
}

void test_profile_is_the_stock_table(void) {
    TEST_ASSERT_EQUAL_UINT8(0x50, cw::kBatinfo[0]);
    TEST_ASSERT_EQUAL_UINT8(0x23, cw::kBatinfo[cw::kBatinfoSize - 1]);
    TEST_ASSERT_EQUAL_UINT(0x60, cw::kRegBatinfo + cw::kBatinfoSize);  // ends at 0x5F
}

void test_decide(void) {
    // Running with our profile: read only.
    AssertAction(cw::Action::kNone, cw::Decide(cw::kModeNormal, 0x0D, 80, true));
    // Ours, but asleep, starting or without a valid SoC: soft reset.
    AssertAction(cw::Action::kRestart, cw::Decide(cw::kModeDefault, 0x0D, 80, true));
    AssertAction(cw::Action::kRestart, cw::Decide(cw::kModeNormal, 0xA0, 80, true));
    AssertAction(cw::Action::kRestart, cw::Decide(cw::kModeNormal, 0x0D, 101, true));
    // Another or no profile: upload, whatever the rest says.
    AssertAction(cw::Action::kUpload, cw::Decide(cw::kModeNormal, 0x0D, 80, false));
    AssertAction(cw::Action::kUpload, cw::Decide(cw::kModeDefault, 0xA0, 0, false));
}

bq::Snapshot Snap(uint16_t mv, uint16_t soc, uint16_t status, uint16_t op) {
    bq::Snapshot s;
    for (size_t i = 0; i < bq::kSnapshotCount; ++i) {
        const uint8_t r = bq::kSnapshotRegs[i];
        s.words[i] = r == bq::kRegVoltage ? mv
                     : r == bq::kRegSoc ? soc
                     : r == bq::kRegBatteryStatus ? status
                     : r == bq::kRegOperationStatus ? op
                                                    : 0;
    }
    return s;
}

void test_bq27220_words_are_little_endian(void) {
    TEST_ASSERT_EQUAL_HEX16(0x0220, bq::Word(0x20, 0x02));
    TEST_ASSERT_EQUAL_UINT32(0xFFFFu, bq::Word(0xFF, 0xFF));
    // Current is signed: 0xFF38 is -200.
    const uint16_t raw = bq::Word(0x38, 0xFF);
    TEST_ASSERT_EQUAL_INT(-200, static_cast<int16_t>(raw));
}

void test_bq27220_sense_resistor_scale(void) {
    // TI's calibration assumes 10 mOhm: the Sticky's 100 mOhm reads 10x high.
    TEST_ASSERT_EQUAL_INT(555, bq::Scale(5550, 100));
    TEST_ASSERT_EQUAL_INT(-120, bq::Scale(-1200, 100));
    TEST_ASSERT_EQUAL_INT(750, bq::Scale(7500, 100));
    TEST_ASSERT_EQUAL_INT(5550, bq::Scale(5550, 10));  // calibrated: as read
    TEST_ASSERT_EQUAL_INT(5550, bq::Scale(5550, 0));
    TEST_ASSERT_EQUAL_INT(1100, bq::Scale(2200, 20));
}

void test_bq27220_temperature(void) {
    TEST_ASSERT_EQUAL_INT(0, bq::TenthsCelsius(2732));
    TEST_ASSERT_EQUAL_INT(251, bq::TenthsCelsius(2983));
    TEST_ASSERT_EQUAL_INT(-100, bq::TenthsCelsius(2632));
}

void test_bq27220_usable_snapshot(void) {
    const uint16_t pres = bq::kStatusBattPres;
    const uint16_t init = bq::kOpInitComp;
    TEST_ASSERT_TRUE(bq::Usable(Snap(3900, 80, pres, init)));
    TEST_ASSERT_FALSE(bq::Usable(Snap(3900, 80, 0, init)));      // no cell
    TEST_ASSERT_FALSE(bq::Usable(Snap(3900, 80, pres, 0)));      // still initialising
    TEST_ASSERT_FALSE(bq::Usable(Snap(0, 80, pres, init)));      // not measured yet
    TEST_ASSERT_FALSE(bq::Usable(Snap(3900, 101, pres, init)));  // no level
    TEST_ASSERT_EQUAL_UINT16(3900, Snap(3900, 80, pres, init).Get(bq::kRegVoltage));
    TEST_ASSERT_EQUAL_UINT16(0, Snap(3900, 80, pres, init).Get(0x7E));  // not in the snapshot
}

void test_bq27220_security_and_level(void) {
    TEST_ASSERT_EQUAL_STRING("sealed", bq::Security(0x0006));
    TEST_ASSERT_EQUAL_STRING("unsealed", bq::Security(0x0004));
    TEST_ASSERT_EQUAL_STRING("full access", bq::Security(0x0002));
    TEST_ASSERT_EQUAL_UINT16(500, bq::PermilleLevel(375, 750, 50));
    TEST_ASSERT_EQUAL_UINT16(998, bq::PermilleLevel(749, 750, 99));  // truncated: never 100 % early
    TEST_ASSERT_EQUAL_UINT16(420, bq::PermilleLevel(0, 0, 42));     // no full charge yet: SoC
    TEST_ASSERT_EQUAL_UINT16(420, bq::PermilleLevel(800, 750, 42)); // nonsense: SoC
}

}  // namespace

void RegisterBatteryTests(void) {
    RUN_TEST(test_bq27220_words_are_little_endian);
    RUN_TEST(test_bq27220_sense_resistor_scale);
    RUN_TEST(test_bq27220_temperature);
    RUN_TEST(test_bq27220_usable_snapshot);
    RUN_TEST(test_bq27220_security_and_level);
    RUN_TEST(test_vcell_formula);
    RUN_TEST(test_version_running);
    RUN_TEST(test_profile_matches_needs_flag_and_bytes);
    RUN_TEST(test_profile_is_the_stock_table);
    RUN_TEST(test_decide);
}
