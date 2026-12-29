idf_component_register(SRCS "radio.c" INCLUDE_DIRS "include"
                       REQUIRES cc1101 rf_analyzer
                       PRIV_REQUIRES esp_driver_rmt esp_timer)
