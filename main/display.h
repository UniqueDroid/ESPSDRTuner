/* SPDX-License-Identifier: GPL-3.0-or-later
 * Runs the board's own display and controls in a task of low priority. */
#pragma once
#include "signals.h"
#include "spectrum.h"
#include "ui.h"
#include <stdint.h>

typedef struct {
    const char *ssid, *password, *address;
    void (*set_mode)(int mode);
    bool (*record)(bool start);
    /* Read the state and the list of signals, return the length of the list. */
    unsigned (*read)(ui_status_t *status, signal_t list[SIGNALS_MAX]);
} display_config_t;

void display_start(const display_config_t *config);
/* Hand over a spectrum. Never waits, drops it if the display is busy. */
void display_spectrum(const uint8_t bins[SPECTRUM_BINS], unsigned centre_mhz, int mode);
/* No data runs to the display between these two. */
void display_hold(void);
void display_release(void);
