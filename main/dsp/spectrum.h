/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <stdint.h>

#define SPECTRUM_BINS 256u

/* Average the power spectra of all complete 256-sample blocks in words.
 * out[0] is the lowest radio frequency, out[128] the tuned one.
 * One step is 0.5 dB and 0 means -110 dBFS or less. */
void spectrum_compute(const uint32_t *words, unsigned n, uint8_t out[SPECTRUM_BINS]);
