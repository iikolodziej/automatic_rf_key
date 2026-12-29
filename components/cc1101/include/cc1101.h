#pragma once
#include "esp_err.h"
#include "rf_protocols.h"

typedef struct { int sclk, mosi, miso, cs; } cc_bus_t;
typedef struct { uint8_t part, version; } cc_info_t;

// Dedicated SPI2 bus. Caller serializes access, including the complete RF session.
esp_err_t cc_init(const cc_bus_t *pins);
esp_err_t cc_probe(cc_info_t *info);
esp_err_t cc_configure(const rf_profile_t *p);
esp_err_t cc_start(bool transmit);
esp_err_t cc_idle(void);
esp_err_t cc_rssi(int *half_dbm);
esp_err_t cc_sleep(void);
