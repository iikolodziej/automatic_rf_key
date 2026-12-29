idf_component_register(SRCS "cc1101.c" "modem.c" INCLUDE_DIRS "include"
                       REQUIRES rf_protocols PRIV_REQUIRES esp_driver_spi esp_driver_gpio esp_timer)
