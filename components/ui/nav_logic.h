#pragma once

// Navigation (x4-design.md): the password list in pages, a tab per page at
// the bottom (at most kTabs shown; with more pages the row scrolls so the
// current one is in it). Left / Right flip the pages (round). A swipe down
// from the top quarter opens Settings, a swipe up from the bottom quarter the
// FIDO2 list (in pages of its own, Left / Right flip them too), a swipe
// right (left to right) the password generator (its Left / Right are its
// own: a new password, typed; Home: a click types, a double click goes back);
// the opposite swipe, their back arrow or Home closes them (Settings' pages: the arrow
// goes back to Settings). Home: the list's first page. Pure (host-tested); the PIN pad stands over all of it while
// the vault is locked.

#include <cstddef>
#include <cstdint>

#include "settings_logic.h"

namespace ui::nav {

enum class Mode : uint8_t {
    kList,      // the password records
    kSettings,  // pulled down from the top
    kFido,      // pulled up from the bottom
    kGen,       // the password generator, pulled in from the left
};

enum class Input : uint8_t {
    kLeft,
    kRight,
    kHome,     // pressed (at once)
    kHomeYes,  // clicked once (400 ms after the release): buttons::Answer::kYes
    kHomeNo,   // clicked twice: buttons::Answer::kNo
};

// Under a dialog (dialog.h) a button only answers: Right or Home x2 is No /
// Cancel (as on FIDO2's prompt); the rest, Home pressed too, do nothing.
constexpr bool DialogCancel(Input in) { return in == Input::kRight || in == Input::kHomeNo; }

// A finger's path on the screen, from where it went down to where it lifted.
enum class Gesture : uint8_t {
    kNone,          // moved, but no swipe (a tap that slid)
    kTap,
    kDownFromTop,   // a swipe down that started in the top quarter
    kUpFromBottom,  // a swipe up that started in the bottom quarter
    kDown,          // a swipe down from elsewhere
    kUp,
    kLeft,          // sideways, mostly horizontally (a FIDO2 row's trash can)
    kRight,
};

inline constexpr int32_t kTapSlop = 24;    // px a tap may slide
inline constexpr int32_t kSwipeMin = 100;  // px a swipe goes, mostly along its axis

constexpr Gesture Classify(int32_t x0, int32_t y0, int32_t x1, int32_t y1, int32_t height) {
    const int32_t dx = x1 - x0;
    const int32_t dy = y1 - y0;
    const int32_t ax = dx < 0 ? -dx : dx;
    const int32_t ay = dy < 0 ? -dy : dy;
    if (ax <= kTapSlop && ay <= kTapSlop) {
        return Gesture::kTap;
    }
    if (ax >= kSwipeMin && ax >= 2 * ay) {
        return dx < 0 ? Gesture::kLeft : Gesture::kRight;
    }
    if (ay < kSwipeMin || ay < 2 * ax) {
        return Gesture::kNone;
    }
    if (dy > 0) {
        return y0 < height / 4 ? Gesture::kDownFromTop : Gesture::kDown;
    }
    return y0 >= height - height / 4 ? Gesture::kUpFromBottom : Gesture::kUp;
}

inline constexpr uint8_t kTabs = 4;

// Pages for `items` in rows of `per_page`: at least one.
constexpr uint8_t PagesFor(size_t items, size_t per_page) {
    const size_t n = per_page == 0 ? 1 : (items + per_page - 1) / per_page;
    return static_cast<uint8_t>(n == 0 ? 1 : n > 255 ? 255 : n);
}

class Nav {
   public:
    constexpr Mode mode() const { return mode_; }
    constexpr uint8_t page() const { return page_; }
    constexpr uint8_t pages() const { return pages_; }
    // The first page with a tab: tabs show pages first() .. first() + tabs() - 1.
    constexpr uint8_t first() const { return first_; }
    constexpr uint8_t tabs() const { return pages_ < kTabs ? pages_ : kTabs; }
    constexpr uint8_t fido_page() const { return fido_page_; }
    constexpr uint8_t fido_pages() const { return fido_pages_; }
    // Settings' page (settings_logic.h Page; 0 the main one).
    constexpr uint8_t settings_page() const { return settings_page_; }
    // The main Settings page's page (of settings_pages(): settings::MainRows),
    // kept while a row's page is open.
    constexpr uint8_t settings_main() const { return settings_main_; }
    constexpr uint8_t settings_pages() const { return settings_pages_; }
    // The bar under the list: the main Settings page's too.
    constexpr bool SettingsPaged() const { return mode_ == Mode::kSettings && settings_page_ == 0; }

    // A row of the main Settings page: its page. True when it changed.
    constexpr bool OpenSettings(uint8_t page) {
        if (mode_ != Mode::kSettings || settings_page_ == page) {
            return false;
        }
        settings_page_ = page;
        return true;
    }

    // The list's page count (records added or gone); the page stays inside.
    // True when the page moved.
    constexpr bool SetPages(uint8_t n) {
        pages_ = n < 1 ? 1 : n;
        const bool moved = page_ >= pages_;
        if (moved) {
            page_ = static_cast<uint8_t>(pages_ - 1);
        }
        Follow();
        return moved;
    }

    // The FIDO2 list's page count; its page stays inside. True when it moved.
    // The main Settings page's pages (the board's: settings::MainRows::pages).
    constexpr void SetSettingsPages(uint8_t n) {
        settings_pages_ = n < 1 ? 1 : n;
        if (settings_main_ >= settings_pages_) {
            settings_main_ = 0;
        }
    }

    constexpr bool SetFidoPages(uint8_t n) {
        fido_pages_ = n < 1 ? 1 : n;
        const bool moved = fido_page_ >= fido_pages_;
        if (moved) {
            fido_page_ = static_cast<uint8_t>(fido_pages_ - 1);
        }
        return moved;
    }

    // The FIDO2 list's bar under it (kFidoBar buttons): back, the page, forward.
    static constexpr uint8_t kFidoBar = 3;

    // A tab: its page; on the FIDO2 list the bar's arrows flip its pages (the
    // page in the middle does nothing). True when it changed.
    constexpr bool Tab(uint8_t index) {
        if (SettingsPaged()) {
            return settings_pages_ > 1 && (index == 0 || index == kFidoBar - 1) &&
                   Apply(index == 0 ? Input::kLeft : Input::kRight);
        }
        if (mode_ == Mode::kFido) {
            if (fido_pages_ < 2 || (index != 0 && index != kFidoBar - 1)) {
                return false;
            }
            return Apply(index == 0 ? Input::kLeft : Input::kRight);
        }
        const uint8_t p = static_cast<uint8_t>(first_ + index);
        if (mode_ != Mode::kList || index >= tabs() || p == page_) {
            return false;
        }
        page_ = p;
        Follow();
        return true;
    }

    // A button. True when anything shown changed. On the generator only a
    // double click of Home goes back (Left, Right and a click are its own).
    constexpr bool Apply(Input in) {
        if (mode_ == Mode::kGen) {
            if (in != Input::kHomeNo) {
                return false;
            }
            mode_ = Mode::kList;
            return true;
        }
        if (in == Input::kHomeYes || in == Input::kHomeNo) {
            return false;  // Home acts when pressed
        }
        if (in == Input::kHome) {
            const bool changed = mode_ != Mode::kList || page_ != 0;
            mode_ = Mode::kList;
            page_ = 0;
            fido_page_ = 0;
            settings_page_ = 0;
            settings_main_ = 0;
            Follow();
            return changed;
        }
        if (SettingsPaged()) {
            if (settings_pages_ < 2) {
                return false;
            }
            settings_main_ = Flip(settings_main_, settings_pages_, in);
            return true;
        }
        if (mode_ == Mode::kFido) {
            if (fido_pages_ < 2) {
                return false;
            }
            fido_page_ = Flip(fido_page_, fido_pages_, in);
            return true;
        }
        if (mode_ != Mode::kList || pages_ < 2) {
            return false;
        }
        page_ = Flip(page_, pages_, in);
        Follow();
        return true;
    }

    // The back arrow of Settings / FIDO2: the list, at the page it was on; on
    // a Settings page, the page above it. True when it changed.
    constexpr bool Back() {
        if (mode_ == Mode::kSettings && settings_page_ != 0) {
            settings_page_ = static_cast<uint8_t>(
                settings::Parent(static_cast<settings::Page>(settings_page_)));
            return true;
        }
        const bool changed = mode_ != Mode::kList;
        mode_ = Mode::kList;
        settings_main_ = 0;
        return changed;
    }

    // A screen by name (console `ui show`), pages kept. True when it changed.
    constexpr bool Open(Mode m) {
        const bool changed = mode_ != m || settings_page_ != 0 || settings_main_ != 0;
        mode_ = m;
        settings_page_ = 0;
        settings_main_ = 0;
        return changed;
    }

    // A swipe. True when the mode changed.
    constexpr bool Swipe(Gesture g) {
        Mode next = mode_;
        switch (mode_) {
            case Mode::kList:
                next = g == Gesture::kDownFromTop    ? Mode::kSettings
                       : g == Gesture::kUpFromBottom ? Mode::kFido
                       : g == Gesture::kRight        ? Mode::kGen
                                                     : mode_;
                break;
            case Mode::kGen:
                next = g == Gesture::kLeft ? Mode::kList : mode_;
                break;
            case Mode::kSettings:
                next = g == Gesture::kUp || g == Gesture::kUpFromBottom ? Mode::kList : mode_;
                break;
            case Mode::kFido:
                next = g == Gesture::kDown || g == Gesture::kDownFromTop ? Mode::kList : mode_;
                break;
        }
        const bool changed = next != mode_;
        mode_ = next;
        if (changed) {
            settings_page_ = 0;  // Settings opens at its main page, the first
            settings_main_ = 0;
        }
        return changed;
    }

   private:
    // Left / Right: the page before / after, round.
    static constexpr uint8_t Flip(uint8_t page, uint8_t pages, Input in) {
        return in == Input::kRight ? static_cast<uint8_t>((page + 1) % pages)
                                   : static_cast<uint8_t>((page + pages - 1) % pages);
    }

    // The tab row scrolls only as far as it takes to show the page.
    constexpr void Follow() {
        if (page_ < first_) {
            first_ = page_;
        } else if (page_ >= first_ + kTabs) {
            first_ = static_cast<uint8_t>(page_ - kTabs + 1);
        }
        const uint8_t last_first = pages_ > kTabs ? static_cast<uint8_t>(pages_ - kTabs) : 0;
        if (first_ > last_first) {
            first_ = last_first;
        }
    }

    Mode mode_ = Mode::kList;
    uint8_t page_ = 0;
    uint8_t pages_ = 1;
    uint8_t first_ = 0;
    uint8_t fido_page_ = 0;
    uint8_t fido_pages_ = 1;
    uint8_t settings_page_ = 0;
    uint8_t settings_main_ = 0;
    uint8_t settings_pages_ = settings::MainFor({}).pages();
};

}  // namespace ui::nav
