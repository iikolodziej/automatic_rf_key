#pragma once
#include "rf_protocols.h"

enum { PROFILE_COUNT = 4 };
typedef struct {
    uint32_t version;
    rf_profile_t slots[PROFILE_COUNT];
} profiles_t;

void profiles_defaults(profiles_t *set);
bool profiles_valid(const profiles_t *set);
bool parse_uint(const char *text, uint32_t limit, uint32_t *value);
// Slot is zero-based. Only publish the candidate after NVS commit succeeds.
bool profiles_edit(profiles_t *set, unsigned slot, bool create,
                   size_t count, const char *const fields[]);
bool profiles_delete(profiles_t *set, unsigned slot);
const rf_profile_t *profiles_button(const profiles_t *set, unsigned button);
