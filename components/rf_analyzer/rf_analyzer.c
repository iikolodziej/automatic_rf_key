#include "rf_analyzer.h"
#include <string.h>

static bool near_duration(uint32_t actual, uint32_t expected)
{
    // Allow a quarter of the nominal interval, inclusive.
    return actual * 4 >= 3 * expected && actual * 4 <= 5 * expected;
}

static bool similar(const rf_pair_t *p, const rf_pair_t *q, size_t count)
{
    for (size_t i = 0; i < count; ++i)
        if (!near_duration(p[i].high_us, q[i].high_us) ||
            !near_duration(p[i].low_us, q[i].low_us)) return false;
    return true;
}

void analyzer_init(analyzer_t *a, const rf_profile_t *profile)
{
    memset(a, 0, sizeof *a);
    if (profile->protocol == RF_LAB) rf_encode(profile, &a->reference);
}

void analyzer_pulse(analyzer_t *a, bool level, uint16_t us)
{
    if (!us) return;
    rf_stats_t *s = &a->stats;
    ++s->pulses;
    s->total_us += us;
    if (us > s->max_us) s->max_us = us;
    if (!s->min_us || us < s->min_us) s->min_us = us;
    if (level) {
        s->high_us += us;
        a->pending_high = us;
        return;
    }
    if (!a->pending_high) return;
    rf_pair_t pair = {a->pending_high, us};
    a->pending_high = 0;
    if (a->count == ANALYSIS_CAP) {
        // Keep a sliding window in continuous noise, but don't count a clipped burst.
        a->overflow = true;
        size_t keep = RF_MAX_PAIRS - 1;
        memmove(a->current, a->current + a->count - keep, keep * sizeof pair);
        a->count = keep;
    }
    a->current[a->count++] = pair;
    // The final low is an idle delimiter and can be cut off by the receiver.
    if (a->reference.count) {
        size_t n = a->reference.count - 1;
        if (a->count >= n && similar(a->current + a->count - n, a->reference.pairs, n))
            ++s->references;
    }
}

void analyzer_gap(analyzer_t *a)
{
    if (a->overflow) {
        ++a->stats.truncated;
        a->prev_count = 0;
    } else if (a->count >= 4) {
        ++a->stats.bursts;
        if (a->count == a->prev_count && similar(a->current, a->previous, a->count))
            ++a->stats.repeats;
        memcpy(a->previous, a->current, a->count * sizeof *a->current);
        a->prev_count = a->count;
    }
    a->pending_high = 0;
    a->count = 0;
    a->overflow = false;
}

void analyzer_reference(const rf_profile_t *profile, rf_stats_t *result)
{
    analyzer_t a;
    analyzer_init(&a, profile);
    for (unsigned r = 0; r < profile->repeat; ++r) {
        for (size_t i = 0; i < a.reference.count; ++i) {
            rf_pair_t pair = a.reference.pairs[i];
            analyzer_pulse(&a, true, pair.high_us);
            analyzer_pulse(&a, false, pair.low_us);
        }
        analyzer_gap(&a);
    }
    *result = a.stats;
}
