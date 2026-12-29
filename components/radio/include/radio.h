#pragma once
#include "cc1101.h"
#include "rf_analyzer.h"

typedef struct {
    rf_stats_t stats;
    int peak_half_dbm;
    unsigned samples;
} radio_report_t;

typedef struct {
    cc_info_t chip;
    bool ready;
    esp_err_t last_error;
} radio_status_t;

// One caller at a time. Return to SPWD after every operation, including errors.
esp_err_t radio_init(const cc_bus_t *pins, int tx_gpio, int rx_gpio);
esp_err_t radio_probe(void);
radio_status_t radio_status(void);
esp_err_t radio_sleep(void);
esp_err_t radio_send(const rf_profile_t *profile);
// seconds == 0 requests an RSSI sample only.
esp_err_t radio_receive(const rf_profile_t *profile, unsigned seconds, radio_report_t *report);
