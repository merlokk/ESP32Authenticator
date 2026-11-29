# The Sticky's power latch, set first thing in the bootloader (power_latch.c).
idf_component_register(SRCS "power_latch.c"
                    PRIV_REQUIRES esp_rom esp_hal_gpio soc)
