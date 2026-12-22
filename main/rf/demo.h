/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <stdint.h>

#define DEMO_CENTRE_MHZ 2437u

/* Fill words with simulated samples in the receiver's format, 80 MS/s around
 * DEMO_CENTRE_MHZ: noise, a steady carrier at 2420 MHz, a 2 MHz wide signal at
 * 2430 MHz, a 16 MHz wide one at 2455 MHz and a narrow one that hops. */
void demo_fill(uint32_t *words, unsigned n);
