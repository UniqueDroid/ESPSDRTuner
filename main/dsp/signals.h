/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include "spectrum.h"
#include <stdbool.h>
#include <stdint.h>

/* Bins this far from the tuned frequency are inside the analogue filter. */
#define SIGNALS_REACH 102u /* about 32 MHz */
#define SIGNALS_MAX   32u

/* One radio signal seen in one or more spectra. Sent to the browser as is. */
typedef struct {
    uint32_t centre_khz, width_khz;
    uint32_t first_ms, last_ms;
    uint32_t hits;  /* spectra that contained the signal */
    uint32_t looks; /* spectra since the first hit that covered its frequency */
    uint8_t level, peak; /* above the noise, one step is 0.5 dB */
    uint8_t reserved[2];
} signal_t;
_Static_assert(sizeof(signal_t) == 28, "part of the browser protocol");

/* Noise level inside the filter, in the units of spectrum_compute(). */
uint8_t signals_noise(const uint8_t bins[SPECTRUM_BINS]);

/* Find the signals in one spectrum around centre_mhz and update the list. */
void signals_add(const uint8_t bins[SPECTRUM_BINS], unsigned centre_mhz, uint32_t now_ms);
void signals_clear(void);
/* Copy the list and return its length. */
unsigned signals_list(signal_t out[SIGNALS_MAX]);
