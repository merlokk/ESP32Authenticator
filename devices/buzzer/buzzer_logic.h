#pragma once

// The pure half of the buzzer (host-tested): the sounds as tones. The
// Sticky's FUET-5018 is a magnetic transducer behind a FET (GPIO48, active
// high): it needs a square wave, 50 % duty; it is loudest near 2.4 kHz
// (Seeed's example beeps at 2400 Hz).

#include <cstddef>
#include <cstdint>

namespace buzzer {

struct Tone {
    uint16_t hz;      // 0: silence for on_ms
    uint16_t on_ms;
    uint16_t off_ms;  // silence after it
};

enum class Sound : uint8_t {
    kClick,      // a key: one short tick
    kAttention,  // FIDO2 waits for a press: two short beeps
    kOk,         // done: low then high
    kError,      // refused: one long low
};

inline constexpr uint16_t kMainHz = 2400;
inline constexpr uint16_t kLowHz = 1800;
inline constexpr uint16_t kHighHz = 3000;
inline constexpr uint16_t kMinHz = 100;
inline constexpr uint16_t kMaxHz = 10000;
inline constexpr uint16_t kMaxMs = 2000;  // console `buzzer beep`

inline constexpr size_t kMaxTones = 3;

struct Melody {
    Tone tones[kMaxTones];
    size_t count;
};

constexpr Melody MelodyFor(Sound s) {
    switch (s) {
        case Sound::kClick: return {{{kMainHz, 15, 0}}, 1};
        case Sound::kAttention: return {{{kMainHz, 80, 80}, {kMainHz, 80, 0}}, 2};
        case Sound::kOk: return {{{kLowHz, 70, 30}, {kHighHz, 110, 0}}, 2};
        case Sound::kError: return {{{kLowHz, 400, 0}}, 1};
    }
    return {{}, 0};
}

inline constexpr Sound kSounds[] = {Sound::kClick, Sound::kAttention, Sound::kOk, Sound::kError};

constexpr const char *Name(Sound s) {
    switch (s) {
        case Sound::kClick: return "click";
        case Sound::kAttention: return "attention";
        case Sound::kOk: return "ok";
        case Sound::kError: return "error";
    }
    return "?";
}

constexpr bool SameText(const char *a, const char *b) {
    while (*a != '\0' && *a == *b) {
        ++a;
        ++b;
    }
    return *a == *b;
}

// A console name to a sound; false: none by that name.
constexpr bool Parse(const char *text, Sound *out) {
    for (const Sound s : kSounds) {
        if (text != nullptr && SameText(text, Name(s))) {
            *out = s;
            return true;
        }
    }
    return false;
}

constexpr uint32_t DurationMs(const Melody &m) {
    uint32_t ms = 0;
    for (size_t i = 0; i < m.count; ++i) {
        ms += m.tones[i].on_ms + m.tones[i].off_ms;
    }
    return ms;
}

}  // namespace buzzer
