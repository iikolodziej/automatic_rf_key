#include "profiles.h"
#include <string.h>

#define VERSION 1
_Static_assert(sizeof(rf_profile_t) == 36, "update NVS schema");
_Static_assert(sizeof(profiles_t) == 148, "update NVS schema");

static rf_profile_t new_profile(unsigned slot)
{
    rf_profile_t p = {.hz = 433920000, .id = 0x10001 + slot, .name = "Lab1",
        .unit_us = 350, .mod = RF_OOK, .protocol = RF_LAB,
        .repeat = 3, .command = 1u << slot, .active = 1};
    p.name[3] += slot;
    return p;
}

void profiles_defaults(profiles_t *set)
{
    set->version = VERSION;
    for (unsigned i = 0; i < PROFILE_COUNT; ++i) {
        set->slots[i] = new_profile(i);
        set->slots[i].button = i + 1;
    }
}

bool profiles_valid(const profiles_t *set)
{
    if (!set || set->version != VERSION) return false;
    unsigned assigned = 0;
    for (unsigned i = 0; i < PROFILE_COUNT; ++i) {
        const rf_profile_t *p = &set->slots[i];
        if (!p->active) continue;
        if (!rf_valid(p)) return false;
        if (p->button) {
            unsigned mask = 1u << p->button;
            if (assigned & mask) return false;
            assigned |= mask;
        }
    }
    return true;
}

bool parse_uint(const char *text, uint32_t limit, uint32_t *value)
{
    if (!text || !*text || !value) return false;
    uint32_t n = 0;
    for (; *text; ++text) {
        unsigned digit = (unsigned)*text - '0';
        if (digit > 9 || digit > limit || n > (limit - digit) / 10) return false;
        n = n * 10 + digit;
    }
    *value = n;
    return true;
}

enum field { NAME, HZ, ID, US, REPEAT, CMD, BUTTON, MOD, PROTO, FIELD_COUNT };
static const char *const keys[] = {
    "name", "hz", "id", "us", "repeat", "cmd", "button", "mod", "proto"
};

static bool apply(rf_profile_t *p, unsigned key, const char *v)
{
    uint32_t n = 0;
    if (key >= HZ && key <= BUTTON) {
        const uint32_t limits[] = {[HZ]=434690000, [ID]=0xfffff, [US]=800,
            [REPEAT]=RF_MAX_REPEATS, [CMD]=15, [BUTTON]=RF_BUTTONS};
        if (!parse_uint(v, limits[key], &n)) return false;
    }
    switch (key) {
    case NAME:
        if (strlen(v) >= sizeof p->name) return false;
        memset(p->name, 0, sizeof p->name);
        strcpy(p->name, v);
        break;
    case HZ: p->hz = n; break;
    case ID: p->id = n; break;
    case US: p->unit_us = n; break;
    case REPEAT: p->repeat = n; break;
    case CMD: p->command = n; break;
    case BUTTON: p->button = n; break;
    case MOD:
        for (unsigned i = 0; i <= RF_FSK; ++i)
            if (!strcmp(v, rf_mod_name(i))) { p->mod = i; return true; }
        return false;
    case PROTO:
        for (unsigned i = 0; i <= RF_ROLLING; ++i)
            if (!strcmp(v, rf_protocol_name(i))) { p->protocol = i; return true; }
        return false;
    default: return false;
    }
    return true;
}

bool profiles_edit(profiles_t *set, unsigned slot, bool create,
                   size_t count, const char *const fields[])
{
    if (slot >= PROFILE_COUNT || !count || !fields || !profiles_valid(set)) return false;
    profiles_t next = *set;
    rf_profile_t *p = &next.slots[slot];
    if (create == (p->active != 0)) return false;
    if (create) *p = new_profile(slot);
    unsigned original = p->protocol, seen = 0;
    for (size_t i = 0; i < count; ++i) {
        const char *eq = strchr(fields[i], '=');
        if (!eq || !eq[1]) return false;
        size_t len = eq - fields[i];
        unsigned k = 0;
        while (k < FIELD_COUNT && (strlen(keys[k]) != len || strncmp(fields[i], keys[k], len))) ++k;
        if (k == FIELD_COUNT || (seen & (1u << k)) || !apply(p, k, eq + 1)) return false;
        seen |= 1u << k;
    }
    if (p->protocol == RF_EV1527 && original != RF_EV1527 && !(seen & (1u << ID)))
        return false;
    if (!profiles_valid(&next)) return false;
    *set = next;
    return true;
}

bool profiles_delete(profiles_t *set, unsigned slot)
{
    if (slot >= PROFILE_COUNT || !set->slots[slot].active) return false;
    memset(&set->slots[slot], 0, sizeof set->slots[slot]);
    return true;
}

const rf_profile_t *profiles_button(const profiles_t *set, unsigned button)
{
    if (button && button <= RF_BUTTONS)
        for (unsigned i = 0; i < PROFILE_COUNT; ++i)
            if (set->slots[i].active && set->slots[i].button == button) return &set->slots[i];
    return NULL;
}
