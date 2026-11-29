# The buzzer: a square wave from LEDC; buzzer_logic.h is pure (host-tested).
idf_component_register(SRCS "buzzer.cpp"
                    INCLUDE_DIRS "."
                    PRIV_REQUIRES boards esp_driver_ledc freertos)
