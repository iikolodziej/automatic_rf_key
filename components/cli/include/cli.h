#pragma once
#include "esp_err.h"

esp_err_t cli_init(void);
void cli_button(unsigned button);
void cli_run(void);
