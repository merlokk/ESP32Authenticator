// The board's power latch set by the 2nd stage bootloader (Sticky,
// hardware-sticky.md#power): Power switches the 3.3 V rail on only while it
// is held, and the app would set the latch ~1.5 s in (image check, PSRAM
// test); here it is ~25 ms. D (hold) high, then a rising edge on the clock
// (lock). boards::Init sets it again (the same D: no change). Off unless
// CONFIG_AUTH_BOOT_POWER_LATCH (sdkconfig.defaults.sticky).

#include "sdkconfig.h"

#if CONFIG_AUTH_BOOT_POWER_LATCH
#include "esp_rom_gpio.h"
#include "esp_rom_sys.h"
#include "hal/gpio_ll.h"
#include "soc/gpio_sig_map.h"

static void output(uint32_t pin, uint32_t level) {
    gpio_ll_set_level(&GPIO, pin, level);  // the level before the driver: no glitch
    esp_rom_gpio_pad_select_gpio(pin);
    esp_rom_gpio_connect_out_signal(pin, SIG_GPIO_OUT_IDX, false, false);
    gpio_ll_output_enable(&GPIO, pin);
}
#endif

// Tells the linker to keep this file (the hooks are weak in the bootloader).
void bootloader_hooks_include(void) {}

void bootloader_before_init(void) {
#if CONFIG_AUTH_BOOT_POWER_LATCH
    output(CONFIG_AUTH_BOOT_POWER_HOLD_GPIO, 1);
    output(CONFIG_AUTH_BOOT_POWER_LOCK_GPIO, 0);
    esp_rom_delay_us(10);
    gpio_ll_set_level(&GPIO, CONFIG_AUTH_BOOT_POWER_LOCK_GPIO, 1);
#endif
}
