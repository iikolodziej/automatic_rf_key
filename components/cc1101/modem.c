#include "modem.h"

bool modem_build(const rf_profile_t *p, modem_t *m)
{
    if (!rf_valid(p) || !m) return false;
    // f_carrier = 26 MHz * FREQ / 2^16. CHANNR and FSCTRL0 are zero.
    uint32_t word = (((uint64_t)p->hz << 16) + 13000000) / 26000000;
    bool fsk = p->mod == RF_FSK;
    *m = (modem_t){
        .freq = {word >> 16, word >> 8, word},
        .format = fsk ? 0x00 : 0x30, // asynchronous, no sync detection
        .deviation = 0x35, // about +/-20.63 kHz for 2-FSK
        .foc = fsk ? 0x16 : 0x14, // FOC_LIMIT must be zero for ASK/OOK
        .frend0 = fsk ? 0x10 : 0x11,
        // TI 433 MHz reference board: high -10 dBm, ASK low -30 dBm.
        .pa = {fsk ? 0x34 : (p->mod == RF_ASK ? 0x12 : 0), 0x34}
    };
    return true;
}

int modem_rssi_half_dbm(uint8_t raw)
{
    return (raw < 128 ? raw : (int)raw - 256) - 2 * 74;
}
