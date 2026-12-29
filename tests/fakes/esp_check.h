#pragma once
#define ESP_RETURN_ON_ERROR(expr, tag, ...) do { \
    esp_err_t result_ = (expr);                      \
    if (result_ != ESP_OK) return result_;           \
} while (0)
