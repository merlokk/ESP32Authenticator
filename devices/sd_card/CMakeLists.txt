# microSD (SDMMC 1-bit, or SPI on the panel's bus) and FAT; sd_policy.h/.cpp are pure (host-tested).
idf_component_register(SRCS "sd_card.cpp" "sd_policy.cpp"
                    INCLUDE_DIRS "."
                    REQUIRES sdmmc
                    PRIV_REQUIRES boards spi_bus esp_driver_sdmmc esp_driver_sdspi esp_driver_gpio fatfs freertos)
