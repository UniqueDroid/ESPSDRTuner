/* SPDX-License-Identifier: GPL-3.0-or-later
 * Host test: cc -Wall -Werror -Imain/dsp tests/test_spectrum.c main/dsp/spectrum.c -lm */
#include "spectrum.h"
#include <assert.h>
#include <math.h>
#include <stdio.h>

#define SAMPLES 4096
static uint32_t words[SAMPLES];

/* Pack a tone the way the hardware does: Q arrives negated. */
static void tone(int cycles_per_block, double amplitude, int dc) {
    for (int k = 0; k < SAMPLES; k++) {
        double phase = 2 * M_PI * cycles_per_block * k / SPECTRUM_BINS;
        int i = (int)lrint(amplitude * cos(phase)) + dc, q = (int)lrint(-amplitude * sin(phase)) + dc;
        words[k] = ((uint32_t)i & 1023u) | (((uint32_t)q & 1023u) << 10) | (55u << 20);
    }
}
static unsigned peak(const uint8_t *bins) {
    unsigned best = 0;
    for (unsigned k = 1; k < SPECTRUM_BINS; k++)
        if (bins[k] > bins[best]) best = k;
    return best;
}

int main(void) {
    uint8_t bins[SPECTRUM_BINS];
    tone(40, 400, 0);
    spectrum_compute(words, SAMPLES, bins);
    assert(peak(bins) == 128 + 40); /* above the tuned frequency: right half */
    double db = bins[168] / 2.0 - 110, expected = 20 * log10(400 / 512.0);
    assert(fabs(db - expected) < 0.6);
    assert(bins[128 - 40] + 80 < bins[168]); /* no mirror image */

    tone(-100, 50, 60);
    spectrum_compute(words, SAMPLES, bins);
    assert(peak(bins) == 128 - 100); /* a DC offset must not win */

    for (int k = 0; k < SAMPLES; k++) words[k] = 0;
    spectrum_compute(words, SAMPLES, bins);
    assert(bins[peak(bins)] == 0);
    puts("spectrum: ok");
}
