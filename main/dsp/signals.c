/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "signals.h"
#include <stdlib.h>
#include <string.h>

#define CENTRE     (SPECTRUM_BINS / 2)
#define FIRST      (CENTRE - SIGNALS_REACH)
#define LAST       (CENTRE + SIGNALS_REACH)
#define INSIDE     (LAST - FIRST + 1)
#define START_STEP 16u /* a signal needs one bin 8 dB above the noise ... */
#define EDGE_STEP  10u /* ... and reaches as far as 5 dB above it */
#define MAX_GAP    4u  /* weaker bins allowed inside one signal */

static signal_t list[SIGNALS_MAX];
static unsigned count;

uint8_t signals_noise(const uint8_t bins[SPECTRUM_BINS]) {
    /* The 30 % quantile ignores signals that fill up to two thirds of the view. */
    uint16_t histogram[256] = {0};
    for (unsigned k = FIRST; k <= LAST; k++) histogram[bins[k]]++;
    unsigned below = 0, code = 0;
    while ((below += histogram[code]) <= INSIDE * 3 / 10) code++;
    return (uint8_t)code;
}

/* Bins are 312.5 kHz apart. Twice the position keeps half bins exact. */
static uint32_t half_bins_to_khz(int half_bins, unsigned centre_mhz) {
    return (uint32_t)((int)centre_mhz * 1000 + half_bins * 625 / 4);
}

static uint32_t distance(uint32_t a, uint32_t b) {
    return a > b ? a - b : b - a;
}

static signal_t *find(uint32_t centre_khz, uint32_t width_khz) {
    signal_t *best = NULL;
    uint32_t best_off = UINT32_MAX;
    for (unsigned k = 0; k < count; k++) {
        uint32_t off = distance(list[k].centre_khz, centre_khz);
        uint32_t wide = list[k].width_khz > width_khz ? list[k].width_khz : width_khz;
        uint32_t limit = wide / 4 > 700 ? wide / 4 : 700;
        uint32_t differ = distance(list[k].width_khz, width_khz);
        if (off <= limit && (differ <= 1300 || differ <= wide / 2) && off < best_off) {
            best = &list[k];
            best_off = off;
        }
    }
    return best;
}

/* A free entry, or the one with the fewest hits, the oldest of those. */
static signal_t *claim(void) {
    if (count < SIGNALS_MAX) return &list[count++];
    signal_t *weakest = &list[0];
    for (unsigned k = 1; k < count; k++)
        if (list[k].hits < weakest->hits ||
            (list[k].hits == weakest->hits && list[k].last_ms < weakest->last_ms))
            weakest = &list[k];
    return weakest;
}

static void report(unsigned from, unsigned to, uint8_t level, unsigned centre_mhz, uint32_t now_ms) {
    uint32_t centre_khz = half_bins_to_khz((int)(from + to) - (int)SPECTRUM_BINS, centre_mhz);
    uint32_t width_khz = (to - from + 1) * 625 / 2;
    signal_t *s = find(centre_khz, width_khz);
    if (!s) {
        s = claim();
        *s = (signal_t){.centre_khz = centre_khz, .width_khz = width_khz, .first_ms = now_ms, .looks = 1};
    } else if (s->hits && s->last_ms == now_ms) {
        return; /* two parts of one signal in the same spectrum */
    } else {
        s->centre_khz = (uint32_t)((int32_t)s->centre_khz + ((int32_t)(centre_khz - s->centre_khz)) / 8);
        s->width_khz = (uint32_t)((int32_t)s->width_khz + ((int32_t)(width_khz - s->width_khz)) / 8);
    }
    s->hits++;
    s->last_ms = now_ms;
    s->level = level;
    if (level > s->peak) s->peak = level;
}

void signals_add(const uint8_t bins[SPECTRUM_BINS], unsigned centre_mhz, uint32_t now_ms) {
    uint8_t clean[SPECTRUM_BINS];
    memcpy(clean, bins, sizeof(clean));
    /* The receiver's own offset shows up at the tuned frequency. */
    uint8_t beside = bins[CENTRE - 2] < bins[CENTRE + 2] ? bins[CENTRE - 2] : bins[CENTRE + 2];
    memset(clean + CENTRE - 1, beside, 3);

    const uint32_t low = half_bins_to_khz(-2 * (int)SIGNALS_REACH, centre_mhz);
    const uint32_t high = half_bins_to_khz(2 * (int)SIGNALS_REACH, centre_mhz);
    for (unsigned k = 0; k < count; k++)
        if (list[k].centre_khz >= low && list[k].centre_khz <= high) list[k].looks++;

    const unsigned noise = signals_noise(clean);
    for (unsigned k = FIRST; k <= LAST; k++) {
        if (clean[k] < noise + EDGE_STEP) continue;
        unsigned from = k, to = k, best = clean[k];
        for (; k <= LAST && k - to <= MAX_GAP; k++) {
            if (clean[k] < noise + EDGE_STEP) continue;
            to = k;
            if (clean[k] > best) best = clean[k];
        }
        k = to;
        if (best >= noise + START_STEP) report(from, to, (uint8_t)(best - noise), centre_mhz, now_ms);
    }
}

void signals_clear(void) {
    count = 0;
}

unsigned signals_list(signal_t out[SIGNALS_MAX]) {
    memcpy(out, list, count * sizeof(*list));
    return count;
}
