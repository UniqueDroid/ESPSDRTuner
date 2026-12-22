/* SPDX-License-Identifier: GPL-3.0-or-later
 * Host test: cc -Wall -Werror -Imain/dsp -Imain/rf tests/test_signals.c main/dsp/signals.c main/dsp/spectrum.c main/rf/demo.c -lm */
#include "demo.h"
#include "signals.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SAMPLES 4096
static uint32_t words[SAMPLES];
static uint8_t bins[SPECTRUM_BINS];
static signal_t list[SIGNALS_MAX];

static const signal_t *near(unsigned n, uint32_t khz, uint32_t width_khz) {
    const signal_t *best = NULL;
    for (unsigned k = 0; k < n; k++)
        if (labs((long)list[k].centre_khz - (long)khz) < 700 && labs((long)list[k].width_khz - (long)width_khz) < 1500 &&
            (!best || list[k].hits > best->hits))
            best = &list[k];
    return best;
}

int main(void) {
    /* Plain noise, also a sloping one, is not a signal. */
    for (int f = 0; f < 2000; f++) {
        for (int k = 0; k < SAMPLES; k++) {
            int i = rand() % 13 - 6, q = rand() % 13 - 6;
            words[k] = ((uint32_t)i & 1023u) | ((uint32_t)q & 1023u) << 10;
        }
        spectrum_compute(words, SAMPLES, bins);
        for (unsigned k = 0; k < SPECTRUM_BINS; k++) bins[k] = (uint8_t)(bins[k] - abs((int)k - 128) / 32);
        signals_add(bins, 2437, (uint32_t)f * 50);
    }
    assert(signals_list(list) == 0);

    /* The offset at the tuned frequency and signals outside the filter are ignored. */
    memset(bins, 60, sizeof(bins));
    bins[127] = bins[129] = 120;
    bins[128] = 140;
    bins[5] = 200;
    signals_add(bins, 2437, 0);
    assert(signals_list(list) == 0);

    /* Position, width and strength of a single signal. */
    memset(bins, 60, sizeof(bins));
    for (int k = 160; k < 168; k++) bins[k] = 100;
    signals_add(bins, 2437, 10);
    signals_add(bins, 2437, 20);
    memset(bins, 60, sizeof(bins));
    signals_add(bins, 2437, 30);
    signals_add(bins, 2000, 40); /* does not cover it */
    assert(signals_list(list) == 1);
    assert(labs((long)list[0].centre_khz - (2437000 + 35500 * 10 / 32)) < 160);
    assert(list[0].width_khz == 2500 && list[0].peak == 40);
    assert(list[0].hits == 2 && list[0].looks == 3 && list[0].first_ms == 10 && list[0].last_ms == 20);
    signals_clear();

    /* The simulated band: every station found, with its share of the time. */
    for (int f = 0; f < 2000; f++) {
        demo_fill(words, SAMPLES);
        spectrum_compute(words, SAMPLES, bins);
        signals_add(bins, DEMO_CENTRE_MHZ, (uint32_t)f * 50);
    }
    unsigned n = signals_list(list);
    for (unsigned k = 0; k < n; k++)
        printf("%u kHz, %u kHz wide, %u/%u, %.1f dB\n", list[k].centre_khz, list[k].width_khz, list[k].hits,
               list[k].looks, list[k].peak / 2.0);
    const signal_t *carrier = near(n, 2420000, 900), *narrow = near(n, 2430000, 2200), *wide = near(n, 2455000, 16600);
    assert(carrier && carrier->hits * 100 / carrier->looks > 90);
    assert(narrow && narrow->hits * 100 / narrow->looks > 12 && narrow->hits * 100 / narrow->looks < 28);
    assert(wide && wide->hits * 100 / wide->looks > 30 && wide->hits * 100 / wide->looks < 48);
    assert(n <= SIGNALS_MAX);
    puts("signals: ok");
}
