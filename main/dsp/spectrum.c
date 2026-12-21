/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "spectrum.h"
#include <math.h>
#include <stdbool.h>

#define N         SPECTRUM_BINS
#define FLOOR_DB  -110.0f
#define FULLSCALE 512.0f
#define TWO_PI    6.28318530718f

static float window[N], cosine[N / 2], sine[N / 2], re[N], im[N], power[N];
static bool ready;

static void init(void) {
    for (unsigned k = 0; k < N; k++) window[k] = 0.5f - 0.5f * cosf(TWO_PI * k / N);
    for (unsigned k = 0; k < N / 2; k++) {
        cosine[k] = cosf(TWO_PI * k / N);
        sine[k] = -sinf(TWO_PI * k / N);
    }
    ready = true;
}

static void fft(void) {
    for (unsigned i = 1, j = 0; i < N; i++) {
        unsigned bit = N >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) {
            float t = re[i];
            re[i] = re[j];
            re[j] = t;
            t = im[i];
            im[i] = im[j];
            im[j] = t;
        }
    }
    for (unsigned len = 2; len <= N; len <<= 1)
        for (unsigned half = len / 2, start = 0; start < N; start += len)
            for (unsigned k = 0; k < half; k++) {
                unsigned a = start + k, b = a + half, w = k * (N / len);
                float br = re[b] * cosine[w] - im[b] * sine[w];
                float bi = re[b] * sine[w] + im[b] * cosine[w];
                re[b] = re[a] - br;
                im[b] = im[a] - bi;
                re[a] += br;
                im[a] += bi;
            }
}

/* Bits 0-9 hold I, bits 10-19 hold Q, both signed. The hardware delivers
 * I - jQ, so Q is negated to put higher frequencies on the right. */
static float word_i(uint32_t w) {
    return (float)((int32_t)(w << 22) >> 22);
}
static float word_q(uint32_t w) {
    return -(float)((int32_t)(w << 12) >> 22);
}

void spectrum_compute(const uint32_t *words, unsigned n, uint8_t out[SPECTRUM_BINS]) {
    if (!ready) init();
    unsigned blocks = n / N;
    float mean_i = 0, mean_q = 0;
    for (unsigned k = 0; k < blocks * N; k++) {
        mean_i += word_i(words[k]);
        mean_q += word_q(words[k]);
    }
    if (blocks) {
        mean_i /= blocks * N;
        mean_q /= blocks * N;
    }
    for (unsigned k = 0; k < N; k++) power[k] = 0;
    for (unsigned block = 0; block < blocks; block++) {
        const uint32_t *w = words + block * N;
        for (unsigned k = 0; k < N; k++) {
            re[k] = (word_i(w[k]) - mean_i) * window[k];
            im[k] = (word_q(w[k]) - mean_q) * window[k];
        }
        fft();
        for (unsigned k = 0; k < N; k++) power[k] += re[k] * re[k] + im[k] * im[k];
    }
    /* The Hann window halves the amplitude of a tone. */
    const float full = FULLSCALE * N / 2;
    for (unsigned k = 0; k < N; k++) {
        float p = blocks ? power[(k + N / 2) % N] / blocks / (full * full) : 0;
        float code = p > 0 ? 2.0f * (10.0f * log10f(p) - FLOOR_DB) : 0;
        out[k] = code < 0 ? 0 : code > 255 ? 255 : (uint8_t)(code + 0.5f);
    }
}
