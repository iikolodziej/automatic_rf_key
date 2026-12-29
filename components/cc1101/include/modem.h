#pragma once
#include "rf_protocols.h"

typedef struct {
    uint8_t freq[3], format, deviation, foc, pa[2], frend0;
} modem_t;

bool modem_build(const rf_profile_t *p, modem_t *m);
int modem_rssi_half_dbm(uint8_t raw);
