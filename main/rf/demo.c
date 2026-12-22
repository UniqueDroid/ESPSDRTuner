/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "demo.h"
#include <math.h>
#include <stdbool.h>
#include <string.h>

#define PERIOD  256u /* every tone fits a whole number of times */
#define TWO_PI  6.28318530718f
#define BIN(mhz) ((int)(((mhz) - (int)DEMO_CENTRE_MHZ) * 16 / 5)) /* 312.5 kHz each */

static float cosine[PERIOD], re[PERIOD], im[PERIOD];
static bool ready;
static uint32_t state = 0x2f6e2b1u;

static uint32_t next(void) {
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return state;
}
static bool chance(unsigned percent) {
    return (next() >> 8) % 100 < percent;
}
/* Nearly normal, standard deviation about 3 steps of the converter. */
static float noise(void) {
    uint32_t r = next();
    return ((int)((r & 255) + (r >> 8 & 255) + (r >> 16 & 255) + (r >> 24)) - 510) / 49.0f;
}

static void add(int from, int to, float amplitude) {
    for (int bin = from; bin <= to; bin++) {
        unsigned phase = next() >> 24, step = (unsigned)(bin + (int)PERIOD) % PERIOD;
        for (unsigned k = 0; k < PERIOD; k++, phase += step) {
            re[k] += amplitude * cosine[phase % PERIOD];
            im[k] += amplitude * cosine[(phase + PERIOD * 3 / 4) % PERIOD];
        }
    }
}

static uint32_t pack(float i, float q) {
    int a = (int)lrintf(i), b = (int)lrintf(-q); /* the hardware delivers I - jQ */
    a = a > 511 ? 511 : a < -512 ? -512 : a;
    b = b > 511 ? 511 : b < -512 ? -512 : b;
    return ((uint32_t)a & 1023u) | ((uint32_t)b & 1023u) << 10;
}

void demo_fill(uint32_t *words, unsigned n) {
    if (!ready) {
        for (unsigned k = 0; k < PERIOD; k++) cosine[k] = cosf(TWO_PI * k / PERIOD);
        ready = true;
    }
    memset(re, 0, sizeof(re));
    memset(im, 0, sizeof(im));
    add(BIN(2420), BIN(2420), 12);
    if (chance(20)) add(BIN(2430) - 3, BIN(2430) + 3, 5);
    if (chance(40)) add(BIN(2455) - 26, BIN(2455) + 26, 8);
    if (chance(60)) {
        int bin = BIN(2407) + (int)(next() >> 8) % (BIN(2467) - BIN(2407));
        add(bin - 1, bin + 1, 10);
    }
    for (unsigned k = 0; k < n; k++) words[k] = pack(re[k % PERIOD] + noise(), im[k % PERIOD] + noise());
}
