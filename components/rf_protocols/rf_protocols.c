#include "rf_protocols.h"
#include <string.h>

const char *rf_mod_name(uint8_t mod)
{
    static const char *names[] = {"ook", "ask", "fsk"};
    return mod <= RF_FSK ? names[mod] : "?";
}

const char *rf_protocol_name(uint8_t protocol)
{
    static const char *names[] = {"lab", "ev1527", "rolling"};
    return protocol <= RF_ROLLING ? names[protocol] : "?";
}

bool rf_valid(const rf_profile_t *p)
{
    if (!p || p->active != 1 || !p->name[0] || !memchr(p->name, 0, sizeof p->name))
        return false;
    for (const char *s = p->name; *s; ++s) {
        if ((unsigned char)*s < 33 || (unsigned char)*s > 126 || *s == '=')
            return false;
    }
    return p->hz >= 433150000 && p->hz <= 434690000 &&
           p->mod <= RF_FSK && p->protocol <= RF_ROLLING &&
           p->id <= 0xfffff && p->command <= 15 && p->button <= RF_BUTTONS &&
           p->unit_us >= 200 && p->unit_us <= 800 &&
           p->repeat >= 1 && p->repeat <= RF_MAX_REPEATS &&
           (p->protocol != RF_EV1527 || (p->mod == RF_OOK && p->id && p->command));
}

static void pair(rf_frame_t *f, unsigned t, unsigned hi, unsigned lo)
{
    f->pairs[f->count++] = (rf_pair_t){hi * t, lo * t};
}

bool rf_encode(const rf_profile_t *p, rf_frame_t *frame)
{
    if (!frame) return false;
    frame->count = 0;
    if (!rf_valid(p) || p->protocol == RF_ROLLING) return false;

    unsigned t = p->unit_us;
    uint32_t word = (p->id << 4) | p->command;
    int bits = 24;
    if (p->protocol == RF_LAB) {
        pair(frame, t, 5, 1);
        word |= UINT32_C(0xa7000000);
        bits = 32;
    } else {
        // EV1527 preamble, then C0..C19 and D0..D3, in wire order.
        pair(frame, t, 1, 31);
    }
    for (int bit = bits - 1; bit >= 0; --bit) {
        bool high = (word >> bit) & 1;
        pair(frame, t, high ? 3 : 1, high ? 1 : 3);
    }
    if (p->protocol == RF_LAB) pair(frame, t, 1, 10);
    return true;
}
