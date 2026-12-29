idf_component_register(SRCS "profiles.c" "storage.c" INCLUDE_DIRS "include"
                       REQUIRES rf_protocols PRIV_REQUIRES nvs_flash)
