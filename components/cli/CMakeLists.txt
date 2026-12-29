idf_component_register(SRCS "cli.c" "line.c" INCLUDE_DIRS "include"
                       PRIV_REQUIRES profile_manager radio power_manager esp_driver_usb_serial_jtag
                                     esp_app_format esp_hw_support)
