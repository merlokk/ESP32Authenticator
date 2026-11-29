# Battery: the fuel gauge (CW2017 on the X4 Pro, BQ27220 on the Sticky:
# voltage, level, current) and the charger STAT line; cw2017_logic.h and
# bq27220_logic.h are pure (host-tested).
idf_component_register(SRCS "battery.cpp"
                    INCLUDE_DIRS "."
                    REQUIRES esp_driver_gpio
                    PRIV_REQUIRES boards i2c_bus freertos)
