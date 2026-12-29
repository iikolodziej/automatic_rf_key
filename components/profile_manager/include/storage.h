#pragma once
#include "profiles.h"
#include "esp_err.h"

esp_err_t storage_load(profiles_t *set);
esp_err_t storage_save(const profiles_t *set);
