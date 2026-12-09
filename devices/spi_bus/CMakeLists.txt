# The board's one SPI bus (SPI2): the e-ink panel and, on the Sticky, the SD
# card on its lines (boards::SpiBus picks the pins).
idf_component_register(SRCS "spi_bus.cpp"
                    INCLUDE_DIRS "."
                    REQUIRES esp_driver_spi
                    PRIV_REQUIRES boards)
