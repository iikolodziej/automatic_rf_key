#include "storage.h"
#include "nvs_flash.h"
#include "nvs.h"

esp_err_t storage_save(const profiles_t *set)
{
    if (!profiles_valid(set)) return ESP_ERR_INVALID_ARG;
    nvs_handle_t handle;
    esp_err_t err = nvs_open("rf_key", NVS_READWRITE, &handle);
    if (err != ESP_OK) return err;
    err = nvs_set_blob(handle, "profiles", set, sizeof *set);
    if (err == ESP_OK) err = nvs_commit(handle);
    nvs_close(handle);
    return err;
}

esp_err_t storage_load(profiles_t *set)
{
    // Do not erase the NVS partition on a format or space error.
    esp_err_t err = nvs_flash_init();
    if (err != ESP_OK) return err;
    nvs_handle_t handle;
    err = nvs_open("rf_key", NVS_READWRITE, &handle);
    if (err != ESP_OK) return err;
    profiles_t next;
    size_t size = sizeof next;
    err = nvs_get_blob(handle, "profiles", &next, &size);
    nvs_close(handle);
    if (err == ESP_ERR_NVS_NOT_FOUND) {
        profiles_defaults(&next);
        err = storage_save(&next);
    }
    if (err != ESP_OK) return err;
    if (size != sizeof next || !profiles_valid(&next)) return ESP_ERR_INVALID_RESPONSE;
    *set = next;
    return ESP_OK;
}
