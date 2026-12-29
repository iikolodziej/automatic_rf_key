#pragma once
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

enum { RF_OOK, RF_ASK, RF_FSK };
enum { RF_LAB, RF_EV1527, RF_ROLLING };
enum { RF_MAX_PAIRS = 34, RF_MAX_REPEATS = 6, RF_BUTTONS = 4 };

// Fixed-size fields form the NVS v1 record. Increment the schema on layout changes.
typedef struct {
    uint32_t hz, id;
    char name[20];
    uint16_t unit_us;
    uint8_t mod, protocol, repeat, command, button, active;
} rf_profile_t;

typedef struct {
    uint16_t high_us, low_us;
} rf_pair_t;

typedef struct {
    rf_pair_t pairs[RF_MAX_PAIRS];
    size_t count;
} rf_frame_t;

bool rf_valid(const rf_profile_t *p);
// Builds exactly one frame from an explicit profile. No input from the analyzer.
bool rf_encode(const rf_profile_t *p, rf_frame_t *frame);
const char *rf_mod_name(uint8_t mod);
const char *rf_protocol_name(uint8_t protocol);
