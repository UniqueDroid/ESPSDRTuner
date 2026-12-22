/* SPDX-License-Identifier: GPL-3.0-or-later */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define SNAPSHOT_RATE_HZ     80000000u
#define SNAPSHOT_MAX_SAMPLES 16380u

/* Record n raw I/Q words at 80 MS/s from the radio, whatever channel it is on
 * right now. Unlike esp-sdr this neither retunes nor disables the transmitter,
 * so Wi-Fi stays usable. On success *words stays valid until the next call. */
bool snapshot_capture(unsigned n, const uint32_t **words, uint32_t *elapsed_us);

/* The capture memory itself, SNAPSHOT_MAX_SAMPLES words, for simulated samples. */
uint32_t *snapshot_buffer(void);
