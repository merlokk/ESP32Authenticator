// The buzzer's sounds (devices/buzzer/buzzer_logic.h).

#include "buzzer_logic.h"
#include "unity.h"

namespace {

void test_buzzer_sounds_have_tones(void) {
    for (const buzzer::Sound s : buzzer::kSounds) {
        const buzzer::Melody m = buzzer::MelodyFor(s);
        TEST_ASSERT_TRUE(m.count > 0 && m.count <= buzzer::kMaxTones);
        for (size_t i = 0; i < m.count; ++i) {
            TEST_ASSERT_TRUE(m.tones[i].hz >= buzzer::kMinHz && m.tones[i].hz <= buzzer::kMaxHz);
            TEST_ASSERT_TRUE(m.tones[i].on_ms > 0);
        }
        // Short: a sound never holds up what it reports.
        TEST_ASSERT_TRUE(buzzer::DurationMs(m) <= 500);
    }
    // Attention: two beeps at the transducer's loudest.
    const buzzer::Melody a = buzzer::MelodyFor(buzzer::Sound::kAttention);
    TEST_ASSERT_EQUAL_size_t(2, a.count);
    TEST_ASSERT_EQUAL_UINT16(2400, a.tones[0].hz);
    TEST_ASSERT_EQUAL_UINT32(240, buzzer::DurationMs(a));
}

void test_buzzer_parse(void) {
    for (const buzzer::Sound s : buzzer::kSounds) {
        buzzer::Sound got = buzzer::Sound::kClick;
        TEST_ASSERT_TRUE(buzzer::Parse(buzzer::Name(s), &got));
        TEST_ASSERT_TRUE(got == s);
    }
    buzzer::Sound got = buzzer::Sound::kOk;
    TEST_ASSERT_FALSE(buzzer::Parse("ok2", &got));
    TEST_ASSERT_FALSE(buzzer::Parse("", &got));
    TEST_ASSERT_FALSE(buzzer::Parse(nullptr, &got));
    TEST_ASSERT_TRUE(got == buzzer::Sound::kOk);  // untouched
}

}  // namespace

void RegisterBuzzerTests(void) {
    RUN_TEST(test_buzzer_sounds_have_tones);
    RUN_TEST(test_buzzer_parse);
}
