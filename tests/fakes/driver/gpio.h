#pragma once
#include <stdint.h>
#include "esp_err.h"
enum { GPIO_MODE_OUTPUT, GPIO_PULLUP_ONLY };
typedef struct { int mode; uint64_t pin_bit_mask; } gpio_config_t;
esp_err_t gpio_config(const gpio_config_t *);
esp_err_t gpio_set_level(int, int);
int gpio_get_level(int);
esp_err_t gpio_set_pull_mode(int, int);
