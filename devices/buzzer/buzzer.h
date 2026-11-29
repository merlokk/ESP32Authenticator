#pragma once

// The board's buzzer (Sticky: GPIO48 through a FET), a square wave from
// LEDC (timer 1, channel 2: the frontlight has timer 0). Sounds play in
// their own task: Play returns at once, a new sound cuts the one playing.
// No buzzer on the board: everything is a no-op (Present false).

#include <cstdint>

#include "buzzer_logic.h"
#include "esp_err.h"

namespace buzzer {

// After boards::Init. ESP_ERR_NOT_SUPPORTED: no buzzer on this board.
esp_err_t Init();
bool Present();

void Play(Sound sound);

// One tone (console `buzzer beep`): kMinHz..kMaxHz, up to kMaxMs.
esp_err_t Beep(uint16_t hz, uint16_t ms);

// Console `buzzer` / hwinfo `[buzzer]`.
void PrintInfo();

}  // namespace buzzer
