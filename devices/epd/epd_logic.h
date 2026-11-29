#pragma once

// The pure half of the 800x480 e-ink panel (host-tested): which controller,
// how a frame maps to its RAM, and the command bytes. 800x480, 1 bit per
// pixel, MSB the leftmost pixel, bit 1 white, rows top to bottom: 100 bytes a
// row, 48000 a frame. The controller varies by batch: the X4 Pro's SSD1677,
// UC8179, UC8279 are from FreeInk (MIT): libs/display/FreeInkDisplay
// (Ssd1677Driver, Uc8179Driver, Uc8279X4Driver, EpdBus) and
// libs/hardware/XteinkDetect; the Sticky's SSD2677 from Seeed's
// OSHW-reTerminal-Sticky (MIT): components/seeed_epaper (driver/ssd2677.c,
// epaper_panel.c).

#include <cstddef>
#include <cstdint>

namespace epd {

inline constexpr uint16_t kWidth = 800;
inline constexpr uint16_t kHeight = 480;
inline constexpr size_t kRowBytes = kWidth / 8;               // 100
inline constexpr size_t kFrameBytes = kRowBytes * kHeight;    // 48000

enum class Controller : uint8_t { kUnknown, kSsd1677, kUc8179, kUc8279, kSsd2677 };

constexpr const char *Name(Controller c) {
    switch (c) {
        case Controller::kSsd1677: return "SSD1677";
        case Controller::kUc8179: return "UC8179";
        case Controller::kUc8279: return "UC8279";
        case Controller::kSsd2677: return "SSD2677";
        case Controller::kUnknown: break;
    }
    return "unknown";
}

// --- Detection ------------------------------------------------------------------
// The SPI data line is bidirectional: a UC81xx answers FLG (0x71, 1 byte) and
// VER (0x70, 5 bytes) on it; an SSD1677 does not, the line floats to all 0xFF
// (pull-up) or all 0x00. An SSD2677 (UC-like commands) answers VER with its
// chip id 0x07 first (Seeed's probe reads that one byte). Two passes must agree.

inline constexpr uint8_t kCmdUcVersion = 0x70;
inline constexpr uint8_t kCmdUcFlags = 0x71;
inline constexpr size_t kVersionSize = 5;
inline constexpr uint8_t kSsd2677ChipId = 0x07;

constexpr bool Floating(const uint8_t (&ver)[kVersionSize]) {
    for (size_t i = 1; i < kVersionSize; ++i) {
        if (ver[i] != ver[0]) {
            return false;
        }
    }
    return true;
}

// FLG a real status with BUSY_N (bit 0) idle, VER not a floating line.
constexpr bool LooksUc81xx(uint8_t flg, const uint8_t (&ver)[kVersionSize]) {
    return flg != 0x00 && flg != 0xFF && (flg & 0x01) != 0 && !Floating(ver);
}

// LUT_VER (VER byte 2) picks the part; unknown values are a UC8179 (FreeInk).
constexpr Controller UcFromLutVersion(uint8_t lut) {
    switch (lut) {
        case 0x02: case 0x03: case 0x41: case 0x42: case 0x67: case 0x68: case 0x69:
            return Controller::kUc8279;
        default:
            return Controller::kUc8179;
    }
}

// Two passes: both VERs starting with the SSD2677 id, or both looking like
// a UC81xx with the same VER, else SSD1677 (it never answers; an inconclusive
// probe keeps the default too). The known UC81xx VERs start with 0x00.
constexpr Controller Detect(uint8_t flg1, const uint8_t (&ver1)[kVersionSize], uint8_t flg2,
                            const uint8_t (&ver2)[kVersionSize]) {
    if (ver1[0] == kSsd2677ChipId && ver2[0] == kSsd2677ChipId) {
        return Controller::kSsd2677;
    }
    if (!LooksUc81xx(flg1, ver1) || !LooksUc81xx(flg2, ver2)) {
        return Controller::kSsd1677;
    }
    for (size_t i = 0; i < kVersionSize; ++i) {
        if (ver1[i] != ver2[i]) {
            return Controller::kSsd1677;
        }
    }
    return UcFromLutVersion(ver1[2]);
}

// The stock firmware's NVS hw_calib/screenType: 1 / 0x0B UC8179, 2 / 0x0C
// UC8279, else SSD1677. Shown only: a flash copied from another unit carries
// its value; the probe decides.
constexpr Controller FromScreenType(uint8_t t) {
    return t == 1 || t == 0x0B ? Controller::kUc8179
           : t == 2 || t == 0x0C ? Controller::kUc8279
                                 : Controller::kSsd1677;
}

// --- Frame to RAM -----------------------------------------------------------------
// A UC81xx is addressed as 600 gates with 480 visible; the SSD1677 as 480
// through a RAM window; the SSD2677 takes 480 rows of 2 bits a pixel
// (Ssd2677Pack). RamRows rows go out; each is a frame row or padding.

constexpr bool IsSsd(Controller c) { return c == Controller::kSsd1677 || c == Controller::kSsd2677; }

constexpr uint16_t RamRows(Controller c) { return IsSsd(c) ? kHeight : 600; }

inline constexpr int kPadRow = -1;  // a row of 0xFF (white)

// Which frame row goes out as RAM row `i`:
// - SSD1677: in order (its window counts Y down).
// - UC8179: bottom row first (PSR SHL set), padding after.
// - UC8279: 120 padding rows first (the gate offset), then in order.
// - SSD2677: bottom row first. Seeed drives both Sticky parts with x mirrored
//   (SSD1677 data entry X down / Y up; the SSD2677 rows mirrored in
//   software), so its SSD2677 stream is laid out as the SSD1677 RAM, which
//   ours (X up / Y down) fills bottom row first. Not yet seen on a unit.
constexpr int FrameRowFor(Controller c, uint16_t i) {
    switch (c) {
        case Controller::kUc8179:
        case Controller::kSsd2677:
            return i < kHeight ? static_cast<int>(kHeight - 1 - i) : kPadRow;
        case Controller::kUc8279:
            return i < 600 - kHeight ? kPadRow : static_cast<int>(i - (600 - kHeight));
        default:
            return i < kHeight ? static_cast<int>(i) : kPadRow;
    }
}

// --- Busy -------------------------------------------------------------------------
// SSD1677: BUSY high while busy. UC81xx, SSD2677: BUSY_N low while busy.
constexpr bool Busy(Controller c, int level) {
    return c == Controller::kSsd1677 ? level != 0 : level == 0;
}

// --- Commands ---------------------------------------------------------------------
// A command and its data bytes, as FreeInk sends them.
struct Cmd {
    uint8_t cmd;
    uint8_t len;
    uint8_t data[10];
};

// UC8179 (Uc8179Driver.cpp). Planes: 0x10 old, 0x13 new.
inline constexpr Cmd kUc8179Init[] = {
    {0x00, 2, {0x3F, 0x0A}},                    // PSR (OEM 0x3B + SHL)
    {0x61, 4, {0x03, 0x20, 0x02, 0x58}},        // TRES 800 x 600
    {0x65, 4, {0x00, 0x00, 0x00, 0x00}},        // GSST
    {0x03, 1, {0x20}},                          // PFS
    {0x06, 4, {0x25, 0x25, 0x3C, 0x25}},        // booster soft start
    {0xE1, 1, {0x02}},
    {0xE3, 1, {0x22}},                          // power saving
};
inline constexpr Cmd kUc8179Full[] = {
    {0x50, 2, {0x29, 0x07}}, {0xE0, 1, {0x02}}, {0xE5, 1, {0x1E}}, {0x00, 2, {0x1F, 0x0A}},
};
inline constexpr Cmd kUc8179Fast[] = {
    {0x50, 2, {0x29, 0x07}}, {0xE0, 1, {0x02}}, {0xE5, 1, {0x5A}}, {0x00, 2, {0x1F, 0x0A}},
    {0x03, 1, {0x20}},       {0xE1, 1, {0x02}},
};
inline constexpr Cmd kUc8179Idle = {0x50, 2, {0xA9, 0x07}};  // CDI after a refresh

// --- 4 grey levels (UC8179; the SSD2677's below) -----------------------------------
// FreeInk's Direct mode (Uc8179Driver configureDirectGrayscale / beginGrayscale,
// UltraChipDirectGrayLuts.h; CrossPoint's sleep images): the stock gray_full
// waveform from a fresh init, no B/W base pass. Two planes select a level per
// pixel, level 0 black .. 3 white: old (0x10) its low bit, new (0x13) its
// high bit (black 0/0, dark 1/0, light 0/1, white 1/1). One full refresh.
// After it the B/W path wants a reset and init (these power registers stay),
// and its first refresh drives every pixel (old = the frame inverted, fast)
// before the full one: the grey charge would show through otherwise.

constexpr bool HasGrey(Controller c) {
    return c == Controller::kUc8179 || c == Controller::kSsd2677;
}
inline constexpr uint8_t kGreyLevels = 4;

// The gray_full packet header {0x67, 0xBF, 0x3F, 0x0D, 0x00, 0x26} unpacked
// as the stock loader does (FUN_4214d79c): PLL, power, VDCS; CDI as a refresh.
inline constexpr Cmd kUc8179GreyPower[] = {
    {0x52, 1, {0x02}},
    {0x30, 1, {0x06}},
    {0x01, 5, {0x17, 0x07, 0x3F, 0x3F, 0x0D}},
    {0x2A, 2, {0x00, 0x00}},
    {0x82, 1, {0x26}},
    {0x50, 2, {0x29, 0x07}},
};

// LUT registers 0x20..0x24: VCOM, then old/new 1/1 (white), 0/1 (light),
// 1/0 (dark), 0/0 (black); 42 bytes each, zero after these.
inline constexpr uint8_t kGreyLutFirst = 0x20;
inline constexpr size_t kGreyLutBytes = 42;
inline constexpr size_t kGreyLutUsed = 18;
inline constexpr uint8_t kUc8179GreyLuts[5][kGreyLutUsed] = {
    {0x00, 0x08, 0x0B, 0x02, 0x03, 0x01, 0x00, 0x0C, 0x02, 0x07, 0x02, 0x01, 0x00, 0x01, 0x00, 0x02, 0x00, 0x01},  // VCOM
    {0x00, 0x08, 0x0B, 0x02, 0x03, 0x01, 0x4A, 0x0C, 0x02, 0x07, 0x02, 0x01, 0x88, 0x01, 0x00, 0x02, 0x00, 0x01},  // white
    {0x80, 0x08, 0x0B, 0x02, 0x03, 0x01, 0x62, 0x0C, 0x02, 0x07, 0x02, 0x01, 0x00, 0x01, 0x00, 0x02, 0x00, 0x01},  // light
    {0x88, 0x08, 0x0B, 0x02, 0x03, 0x01, 0x60, 0x0C, 0x02, 0x07, 0x02, 0x01, 0x00, 0x01, 0x00, 0x02, 0x00, 0x01},  // dark
    {0xA8, 0x08, 0x0B, 0x02, 0x03, 0x01, 0x44, 0x0C, 0x02, 0x07, 0x02, 0x01, 0x04, 0x01, 0x00, 0x02, 0x00, 0x01},  // black
};

// UC8279, the X4 Pro variant (Uc8279X4Driver.cpp). The PSR with REG cleared
// is written after power on, or it does not latch.
inline constexpr Cmd kUc8279Init[] = {
    {0x00, 2, {0x37, 0x4D}},                    // PSR
    {0x61, 4, {0x03, 0x20, 0x02, 0x58}},        // TRES 800 x 600
    {0x65, 4, {0x00, 0x00, 0x00, 0x00}},        // GSST
    {0x03, 1, {0x20}},                          // PFS
    {0x30, 1, {0x0E}},                          // PLL
    {0xE1, 1, {0x02}},
};
inline constexpr Cmd kUc8279Full[] = {{0x50, 1, {0x97}}, {0xE0, 1, {0x02}}, {0xE5, 1, {0x1E}}};
inline constexpr Cmd kUc8279Fast[] = {
    {0x50, 1, {0xD7}}, {0xE0, 1, {0x02}}, {0xE5, 1, {0x5A}}, {0x03, 1, {0x20}}, {0xE1, 1, {0x02}},
};
inline constexpr Cmd kUc8279Psr = {0x00, 2, {0x17, 0x4D}};
// The fast refresh's window, x 0..799, gates 120..599: without it a fast
// refresh scans but develops nothing.
inline constexpr Cmd kUc8279Window = {
    0x90, 9, {0x00, 0x00, 0x03, 0x1F, 0x00, 0x78, 0x02, 0x57, 0x01}};

inline constexpr uint8_t kUcPowerOn = 0x04;
inline constexpr uint8_t kUcPowerOff = 0x02;
inline constexpr uint8_t kUcRefresh = 0x12;
inline constexpr uint8_t kUcPartialIn = 0x91;
inline constexpr uint8_t kUcPartialOut = 0x92;
inline constexpr uint8_t kUcOld = 0x10;
inline constexpr uint8_t kUcNew = 0x13;
inline constexpr Cmd kUcDeepSleep = {0x07, 1, {0xA5}};

// SSD1677 (Ssd1677Driver.cpp, ssd1677DefaultConfig). After SW reset: 10 ms,
// then BUSY. RAM: 0x24 new (BW), 0x26 old (RED).
inline constexpr Cmd kSsdInit[] = {
    {0x18, 1, {0x80}},                          // internal temperature sensor
    {0x0C, 5, {0xAE, 0xC7, 0xC3, 0xC0, 0x80}},  // booster soft start
    {0x01, 3, {0xDF, 0x01, 0x02}},              // 480 gates, SM
    {0x3C, 1, {0x80}},                          // border
    {0x11, 1, {0x01}},                          // X up, Y down
    {0x44, 4, {0x00, 0x00, 0x1F, 0x03}},        // X 0..799
    {0x45, 4, {0xDF, 0x01, 0x00, 0x00}},        // Y 479..0
};
inline constexpr Cmd kSsdCursor[] = {{0x4E, 2, {0x00, 0x00}}, {0x4F, 2, {0xDF, 0x01}}};
inline constexpr Cmd kSsdFull[] = {{0x21, 1, {0x40}}, {0x3C, 1, {0xC0}}, {0x22, 1, {0xF7}}};
inline constexpr Cmd kSsdFast[] = {{0x21, 1, {0x00}}, {0x3C, 1, {0xC0}}, {0x22, 1, {0xFC}}};
inline constexpr Cmd kSsdPowerOff[] = {{0x3C, 1, {0x80}}, {0x22, 1, {0x03}}};
inline constexpr uint8_t kSsdSwReset = 0x12;
inline constexpr uint8_t kSsdActivate = 0x20;
inline constexpr uint8_t kSsdNew = 0x24;
inline constexpr uint8_t kSsdOld = 0x26;
inline constexpr Cmd kSsdDeepSleep = {0x10, 1, {0x03}};

// SSD2677 (Seeed's ssd2677.c, the 3.97" "3D97 V2" panel): UC-style
// commands, one plane of 2 bits a pixel (DTM1, 0x10), 200 bytes a row. A
// pixel's pair is old << 1 | new (old the frame on the glass, new the next;
// a full refresh sends old = new): white 11, black 00. Grey: old the level's
// low bit, new its high bit (dark 10, light 01), the planes RefreshGrey takes.
// Before each refresh the waveform is latched for the panel's temperature
// (0x40, read back on the data line): E0 = 0x12, E6 = the waveform, A5, BUSY.
inline constexpr size_t kSsd2677RowBytes = kWidth / 4;  // 200

// Pixel pairs for one byte of each frame, the leftmost pixel in bits 15..14.
constexpr uint16_t Ssd2677Pack(uint8_t old_byte, uint8_t new_byte) {
    uint16_t out = 0;
    for (int i = 0; i < 8; ++i) {
        const int pair = (((old_byte >> (7 - i)) & 1) << 1) | ((new_byte >> (7 - i)) & 1);
        out = static_cast<uint16_t>(out | (pair << (14 - 2 * i)));
    }
    return out;
}

// Waveforms by temperature (deg C as the controller reads it; over 127 is
// a bad read: the coldest).
constexpr uint8_t Ssd2677FullWaveform(uint8_t t) {
    return t <= 10 ? 0xE8 : t <= 20 ? 0xEB : t <= 30 ? 0xEE : t <= 127 ? 0xF1 : 0xE8;
}
constexpr uint8_t Ssd2677FastWaveform(uint8_t t) {
    return t <= 10 ? 0x08 : t <= 20 ? 0x0F : t <= 30 ? 0x19 : t <= 127 ? 0x23 : 0x08;
}
constexpr uint8_t Ssd2677GreyWaveform(uint8_t t) { return t <= 15 ? 0xF1 : t <= 127 ? 0xFA : 0xF1; }

// After reset: BUSY, the PSR, BUSY, the rest, BUSY.
inline constexpr Cmd kSsd2677Psr = {0x00, 2, {0x2F, 0x0E}};
inline constexpr Cmd kSsd2677Init[] = {
    {0x06, 4, {0x0F, 0x8B, 0x93, 0xC1}},                          // booster
    {0xE7, 1, {0xC1}},
    {0x30, 1, {0x08}},                                            // PLL
    {0x50, 1, {0x77}},                                            // CDI
    {0x62, 8, {0x76, 0x76, 0x76, 0x5A, 0x9D, 0x8A, 0x76, 0x62}},  // timing
    {0x61, 4, {0x03, 0x20, 0x02, 0xA8}},                          // TRES 800 x 680
    {0xE0, 1, {0x10}},
    {0x65, 4, {0x00, 0x00, 0x00, 0x00}},                          // GSST
    {0xE9, 1, {0x01}},
};
inline constexpr uint8_t kSsd2677Temperature = 0x40;
inline constexpr Cmd kSsd2677LatchMode = {0xE0, 1, {0x12}};
inline constexpr uint8_t kSsd2677Waveform = 0xE6;
inline constexpr uint8_t kSsd2677Latch = 0xA5;
inline constexpr Cmd kSsd2677Refresh = {0x12, 1, {0x00}};
inline constexpr Cmd kSsd2677PowerOff = {0x02, 1, {0x00}};

// Reset: RST high, low (SSD2677 20 ms), high, 10 ms each; a UC81xx then
// settles 50 ms more (the SSDs wait for BUSY instead).
inline constexpr uint32_t kResetStepMs = 10;
constexpr uint32_t ResetLowMs(Controller c) { return c == Controller::kSsd2677 ? 20 : kResetStepMs; }
constexpr uint32_t ResetSettleMs(Controller c) { return IsSsd(c) ? 0 : 50; }

// What the bezel hides of the frame, in frame coordinates (landscape, row 0
// on top), measured on our unit with `epd test edges` (4 px steps) held as a
// book: its top is the frame's left (x 0), its sides the frame's top and
// bottom, its bottom the frame's right. FreeInk (T/R/B/L): 9 / 7 / 3 / 7.
inline constexpr uint8_t kInsetTop = 4;
inline constexpr uint8_t kInsetRight = 2;
inline constexpr uint8_t kInsetBottom = 4;
inline constexpr uint8_t kInsetLeft = 8;

inline constexpr uint32_t kBusyTimeoutMs = 30000;
inline constexpr uint32_t kSpiHz = 10000000;  // FreeInk on every X4 Pro batch

}  // namespace epd
