/* SPDX-License-Identifier: GPL-3.0-or-later
 * The views on the board's own display. No hardware in here: the display task
 * feeds in spectra, the state and the input and gets back strips of pixels.
 * Not thread-safe: all calls come from one task. */
#pragma once
#include "keys.h"
#include "signals.h"
#include "spectrum.h"
#include <stdbool.h>
#include <stdint.h>

/* Same numbers as capture_mode_t and as in the browser protocol. */
enum { UI_OFF, UI_HOME, UI_BAND, UI_DEMO };
typedef enum { UI_TUNER, UI_SPECTRUM, UI_SIGNALS, UI_CONNECTION, UI_VIEWS } ui_view_t;

typedef struct {
    int width, height; /* 170 x 320 with two buttons or 240 x 320 with touch */
    bool touch;
    const char *ssid, *password, *address;
    /* What the user asked for. The answer comes back with ui_status(). */
    void (*set_mode)(int mode);
    bool (*record)(bool start); /* false: there is no room left */
} ui_config_t;

typedef struct {
    int mode;
    unsigned stations;
    bool recording;
    uint32_t recorded_ms;
} ui_status_t;

bool ui_init(const ui_config_t *config); /* false: out of memory */
void ui_show(ui_view_t view);
void ui_spectrum(const uint8_t bins[SPECTRUM_BINS], unsigned centre_mhz, int mode);
void ui_status(const ui_status_t *status);
void ui_signals(const signal_t *list, unsigned count, uint32_t now_ms);
void ui_key(key_event_t key);
/* Called while a finger is down and once more when it is lifted. */
void ui_touch(bool down, int x, int y);

/* Send everything that changed. push may change the pixels it is given. */
#define UI_STRIP 8 /* rows at most in one call of push */
typedef void (*ui_push_t)(int y, int height, uint16_t *pixels);
void ui_paint(uint32_t now_ms, uint16_t *pixels, ui_push_t push);
