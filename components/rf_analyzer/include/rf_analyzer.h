#pragma once
#include "rf_protocols.h"

enum { ANALYSIS_CAP = 64 };
typedef struct {
    uint32_t pulses, high_us, total_us;
    uint16_t min_us, max_us;
    uint32_t bursts, repeats, references, truncated;
} rf_stats_t;

typedef struct {
    rf_stats_t stats;
    rf_pair_t current[ANALYSIS_CAP], previous[ANALYSIS_CAP];
    size_t count, prev_count;
    bool overflow;
    uint16_t pending_high;
    rf_frame_t reference;
} analyzer_t;

void analyzer_init(analyzer_t *a, const rf_profile_t *profile);
void analyzer_pulse(analyzer_t *a, bool level, uint16_t duration_us);
void analyzer_gap(analyzer_t *a);
void analyzer_reference(const rf_profile_t *profile, rf_stats_t *result);
