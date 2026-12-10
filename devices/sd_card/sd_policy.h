#pragma once

// The pure half of the SD card (host-tested, with sd_policy.cpp): the mount
// retry plan, paths under the mount point, sizes for people. The mount
// sequence is from FreeInk
// (docs/xteink-x4pro-support.md, SdmmcBlockDevice::begin): power-cycle the
// card before every attempt, validate with a real sector read, keep the power
// on afterwards.

#include <cstddef>
#include <cstdint>

namespace sd_card {

// The power enable before each attempt: off this long, then on
// this long before the first command.
inline constexpr uint32_t kPowerOffMs = 80;
inline constexpr uint32_t kPowerOnMs = 120;

inline constexpr int kMaxAttempts = 4;

// What an attempt ran into, as the driver sees it.
enum class Outcome : uint8_t {
    kOk,
    kNoAnswer,      // the card does not answer (none inserted, or not yet)
    kNoCard,        // the card-detect line says none: no attempt made
    kNoFilesystem,  // a card, but no FAT on it: never formatted here
    kFailed,        // anything else: a marginal data path, a bad read
};

// Clock for attempt `i` (0-based). SDMMC: 40 MHz twice, then 20 MHz. SPI
// (sdspi tops out at 20 MHz; the Sticky's card is on the panel's FPC lines):
// 20 MHz twice, then 10 MHz.
constexpr uint32_t AttemptKhz(bool spi, int i) {
    return (i < 2 ? 40000u : 20000u) / (spi ? 2u : 1u);
}

// Whether to try again after attempt `i` ended with `o`, given how many
// attempts in a row the card did not answer. A missing card costs two
// attempts; a card without FAT none (retrying does not make one).
constexpr bool Retry(int i, Outcome o, int no_answer_in_a_row) {
    if (o == Outcome::kOk || o == Outcome::kNoFilesystem || o == Outcome::kNoCard ||
        i + 1 >= kMaxAttempts) {
        return false;
    }
    return o != Outcome::kNoAnswer || no_answer_in_a_row < 2;
}

// The card-detect line (Sticky), polled: a card in or out counts once the
// line has read the other way kDetectStableSamples times in a row (contacts
// bounce while a card slides in).
inline constexpr uint32_t kDetectPollMs = 100;
inline constexpr int kDetectStableSamples = 5;

class DetectFilter {
public:
    constexpr explicit DetectFilter(bool in) : in_(in) {}
    // True when the debounced state changes (In() is the new one).
    constexpr bool Sample(bool in) {
        if (in == in_) {
            count_ = 0;
            return false;
        }
        if (++count_ < kDetectStableSamples) {
            return false;
        }
        in_ = in;
        count_ = 0;
        return true;
    }
    constexpr bool In() const { return in_; }

private:
    bool in_;
    int count_ = 0;
};

// Without a card-detect line (X4 Pro) the card itself is polled every
// kProbePollMs: a mounted one is asked for its status (CMD13), no answer
// twice kProbeRetryMs apart and it is out; one that did not answer (none at
// boot, or pulled out) is looked for with a quiet mount attempt.
inline constexpr uint32_t kProbePollMs = 5000;
inline constexpr uint32_t kProbeRetryMs = 200;

enum class Probe : uint8_t {
    kNone,    // nothing to ask
    kStatus,  // CMD13 to the mounted card
    kLook,    // one quiet mount attempt
};

// A poll: the card `mounted`, `lent` to a USB host (the card reader has it:
// hands off), the last mount outcome `last`. A card that answered but did
// not mount (no FAT, failing) is left to `sd mount`: a look would
// power-cycle it at every poll.
constexpr Probe NextProbe(bool mounted, bool lent, Outcome last) {
    if (lent) {
        return Probe::kNone;
    }
    if (mounted) {
        return Probe::kStatus;
    }
    return last == Outcome::kNoAnswer || last == Outcome::kNoCard ? Probe::kLook : Probe::kNone;
}

constexpr const char *Name(Outcome o) {
    switch (o) {
        case Outcome::kOk: return "mounted";
        case Outcome::kNoAnswer: return "no card (no answer)";
        case Outcome::kNoCard: return "no card";
        case Outcome::kNoFilesystem: return "no FAT file system (left as is)";
        case Outcome::kFailed: return "failed";
    }
    return "?";
}

// `base` + "/" + `rel` into `out`. Refuses ".." components (nothing outside
// the card), a too long result, and control characters. A leading "/" in
// `rel` is the card's root; "" or "/" is the root itself. No trailing "/".
bool JoinPath(const char *base, const char *rel, char *out, size_t size);

// 1023 B, 1.5 KB, 31.9 MB, 29.7 GB (binary units, one decimal).
void FormatBytes(uint64_t bytes, char *out, size_t size);

}  // namespace sd_card
