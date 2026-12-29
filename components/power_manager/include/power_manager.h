#pragma once
#include <stdbool.h>
#include "esp_err.h"

typedef void (*button_handler_t)(unsigned button);
esp_err_t power_init(int led_pin, bool active_low, const int *buttons, button_handler_t handler);
void power_led(bool on);
bool power_has_buttons(void);
// The caller must put CC1101 to sleep before requesting MCU sleep.
esp_err_t power_sleep(bool deep);
