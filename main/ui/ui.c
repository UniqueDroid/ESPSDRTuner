/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "ui.h"
#include "gfx.h"
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* Colours from branding/tokens.json. Red belongs to the needle alone. */
#define YELLOW  RGB(0xff, 0xd0, 0x00)
#define INK     RGB(0x10, 0x1b, 0x33) /* on yellow */
#define NEEDLE  RGB(0xc7, 0x1c, 0x0c)
#define GROUND  RGB(0x0d, 0x17, 0x30)
#define LIGHT   RGB(0xee, 0xf2, 0xf7) /* on ground */
#define MUTED   RGB(0xaa, 0xb6, 0xcd)
#define LINE    RGB(0x33, 0x43, 0x6b)
#define EDGE    RGB(0x84, 0x93, 0xb3)
#define WHITE   RGB(0xff, 0xff, 0xff)

/* All spectra land in one grid from 2372 MHz, so that the views around the
 * channels 1 and 13 join up. The browser page does the same. */
#define GRID_LOW  2372
#define GRID      448
#define SEAM      224
#define BINS(mhz) ((mhz) * 16 / 5) /* 312.5 kHz each */
#define INSIDE    102              /* bins inside the analogue filter, each side */
#define LEVEL_FLOOR 10             /* the scale starts 5 dB below the noise ... */
#define LEVEL_RANGE 110            /* ... and covers 55 dB, in steps of 0.5 dB */

#define WIDEST 240
enum { HEAD = 1, TRACE = 2, DIAL = 4, FALL = 8, BODY = 16, FOOT = 32, ALL = 63 };

static ui_config_t config;
static ui_status_t status;
static ui_view_t view = UI_SPECTRUM;
static unsigned dirty = ALL;
static bool menu;
static uint32_t now;
static uint32_t refused_at; /* a recording could not start, 0: never */

static int frequency = 2437, centre = 2437, span = 80, step = 1;

/* Levels 1..255, 0 = nothing received there yet. */
static uint8_t current[GRID];
static uint16_t average[GRID]; /* level * 256 */
static int shown_mode = UI_OFF, floors[2]; /* noise * 16, 0 = unknown */
static unsigned halves;

/* The waterfall in cells of cell x 2 pixels, a ring of rows. */
static uint8_t *history, pending[WIDEST];
static int cell, columns, rows, newest;
static unsigned merged;

static signal_t found[SIGNALS_MAX];
static unsigned found_count;

/* ---- Layout ---- */
typedef struct {
    int trace, trace_height, fall, foot; /* top edges */
} layout_t;
#define DIAL_HEIGHT 23
static layout_t layout(void) {
    const bool tuner = view == UI_TUNER;
    layout_t l;
    if (config.touch) {
        l.trace = tuner ? 102 : 44;
        l.trace_height = tuner ? 58 : 68;
    } else {
        l.trace = tuner ? 86 : 32;
        l.trace_height = tuner ? 58 : 72;
    }
    l.fall = l.trace + l.trace_height + DIAL_HEIGHT;
    l.foot = config.height - (config.touch ? 44 : 26);
    return l;
}
static int head_height(void) {
    return config.touch ? 44 : 30;
}

/* ---- Tuning ---- */
static void range(int *low, int *high) {
    *low = status.mode == UI_BAND ? 2400 : 2397;
    *high = status.mode == UI_BAND ? 2484 : 2477;
}
static int view_width(void) {
    int low, high;
    range(&low, &high);
    return span == 80 ? high - low : span;
}
static int view_low(void) {
    int low, high, width = view_width(), first = centre - width / 2;
    range(&low, &high);
    if (first > high - width) first = high - width;
    return first < low ? low : first;
}
static int x_of(int mhz) {
    return ((mhz - view_low()) * 2 * config.width / view_width() + 1) / 2;
}
static void clear_history(void) {
    if (history) memset(history, 0, (size_t)(columns * rows));
    memset(pending, 0, sizeof(pending));
    merged = 0;
    newest = 0;
}
static void tune(int mhz, bool recentre) {
    int low, high;
    const int before = view_low(), width = view_width();
    range(&low, &high);
    frequency = mhz < low ? low : mhz > high ? high : mhz;
    const int first = view_low();
    if (recentre || frequency < first || frequency > first + view_width()) centre = frequency;
    if (view_low() != before || view_width() != width) clear_history();
    dirty |= ALL;
}
/* The buttons only count up conveniently, so the end leads back to the start. */
static void tune_by(int mhz) {
    int low, high, to = frequency + mhz;
    range(&low, &high);
    if (frequency == high && mhz > 0) to = low;
    else if (frequency == low && mhz < 0) to = high;
    tune(to, false);
}
static void next_span(void) {
    span = span == 80 ? 40 : span == 40 ? 16 : 80;
    clear_history();
    tune(frequency, true);
}
static void next_step(void) {
    step = step == 1 ? 5 : step == 5 ? 10 : 1;
    dirty |= ALL;
}
static void next_mode(void) {
    config.set_mode(status.mode == UI_HOME ? UI_BAND : status.mode == UI_BAND ? UI_DEMO : UI_HOME);
}
static void toggle_recording(void) {
    if (config.record(!status.recording)) {
        status.recording = !status.recording;
        status.recorded_ms = 0;
    } else {
        refused_at = now ? now : 1;
    }
    dirty |= HEAD | FOOT;
}
static const char *mode_name(void) {
    static const char *const names[] = {"Pause", "Kanal 6", "Band", "Demo"};
    return names[status.mode & 3];
}

/* ---- Data ---- */
static uint8_t noise_of(const uint8_t *bins) {
    /* The 20 % quantile, like the browser page. */
    uint16_t histogram[256] = {0};
    for (int k = 128 - INSIDE; k < 128 + INSIDE; k++) histogram[bins[k]]++;
    unsigned below = 0, code = 0;
    while ((below += histogram[code]) <= 2 * INSIDE / 5) code++;
    return (uint8_t)code;
}

/* Strongest level in column k of n. Stretches the grid if it is too coarse. */
static uint8_t column(const uint8_t *grid, int k, int n) {
    const int first = BINS(view_low() - GRID_LOW), count = BINS(view_width());
    int from = first + k * count / n, to = first + (k + 1) * count / n;
    uint8_t best = grid[from];
    for (int g = from + 1; g < to; g++)
        if (grid[g] > best) best = grid[g];
    return best;
}

static void clear_band(void) {
    memset(current, 0, sizeof(current));
    memset(average, 0, sizeof(average));
    memset(floors, 0, sizeof(floors));
    halves = 0;
    clear_history();
    dirty |= TRACE | FALL | BODY;
}

void ui_spectrum(const uint8_t bins[SPECTRUM_BINS], unsigned centre_mhz, int mode) {
    const int offset = BINS((int)centre_mhz - 40 - GRID_LOW);
    if (offset < 0 || offset + (int)SPECTRUM_BINS > GRID) return;
    if (mode != shown_mode) {
        shown_mode = mode;
        clear_band();
    }
    const bool band = mode == UI_BAND, upper = band && centre_mhz > 2437;
    int *floor = &floors[upper], noise = noise_of(bins) * 16;
    *floor = *floor ? *floor + (noise - *floor) / 8 : noise;
    const int from = upper ? SEAM - offset : 0, to = band && !upper ? SEAM - offset : (int)SPECTRUM_BINS;
    for (int k = from; k < to; k++) {
        int v = (bins[k] - *floor / 16 + LEVEL_FLOOR) * 255 / LEVEL_RANGE;
        v = v < 1 ? 1 : v > 255 ? 255 : v;
        current[offset + k] = (uint8_t)v;
        uint16_t *a = &average[offset + k];
        *a = *a ? (uint16_t)(*a + (v * 256 - *a) / 4) : (uint16_t)(v * 256);
    }
    dirty |= TRACE | BODY;
    if (band) {
        halves |= upper ? 2 : 1;
        if (halves != 3) return;
        halves = 0;
    }
    /* Two quick spectra or one slow sweep make a row. */
    for (int k = 0; k < columns; k++) {
        uint8_t v = column(current, k, columns);
        if (v > pending[k]) pending[k] = v;
    }
    if (++merged < (band ? 1 : 2)) return;
    newest = (newest + rows - 1) % rows;
    memcpy(history + newest * columns, pending, (size_t)columns);
    memset(pending, 0, sizeof(pending));
    merged = 0;
    dirty |= FALL;
}

void ui_status(const ui_status_t *s) {
    const ui_status_t old = status;
    status = *s;
    if (status.mode != old.mode) {
        clear_history();
        tune(frequency, false);
    }
    if (status.stations != old.stations) dirty |= BODY;
    if (status.recording != old.recording || status.recorded_ms / 1000 != old.recorded_ms / 1000)
        dirty |= HEAD | FOOT;
}

/* The rows that fit, those seen most often, in the order of their frequency. */
static int visible_signals(void) {
    return config.touch ? 4 : 5;
}
static int by_frequency(const void *a, const void *b) {
    const uint32_t x = ((const signal_t *)a)->centre_khz, y = ((const signal_t *)b)->centre_khz;
    return (x > y) - (x < y);
}
static uint32_t share(const signal_t *s) { /* percent of the time */
    return s->looks ? s->hits * 100 / s->looks : 0;
}
static int by_share(const void *a, const void *b) {
    const uint32_t x = share(a), y = share(b);
    return x != y ? (x < y) - (x > y) : by_frequency(a, b);
}
void ui_signals(const signal_t *list, unsigned count, uint32_t now_ms) {
    found_count = 0;
    for (unsigned k = 0; k < count && k < SIGNALS_MAX; k++)
        if (list[k].hits >= 3 && share(&list[k]) >= 5 && now_ms - list[k].last_ms < 10000)
            found[found_count++] = list[k];
    qsort(found, found_count, sizeof(*found), by_share);
    if (found_count > (unsigned)visible_signals()) found_count = (unsigned)visible_signals();
    qsort(found, found_count, sizeof(*found), by_frequency);
    if (view == UI_SIGNALS) dirty |= BODY;
}

/* ---- Input ---- */
void ui_show(ui_view_t next) {
    view = next;
    menu = false;
    dirty = ALL;
}

void ui_key(key_event_t key) {
    const bool tuning = view == UI_TUNER || view == UI_SPECTRUM;
    switch (key) {
    case KEY_LEFT: ui_show((view + 1) % UI_VIEWS); break;
    case KEY_LEFT_LONG: next_span(); break;
    case KEY_RIGHT: tuning ? tune_by(step) : next_mode(); break;
    case KEY_RIGHT_TWICE:
        if (tuning) tune_by(-step);
        break;
    case KEY_RIGHT_LONG: next_step(); break;
    case KEY_BOTH: toggle_recording(); break;
    case KEY_NONE: break;
    }
}

static const int foot_edge[] = {0, 52, 120, 176, 240};

#define MENU_ITEMS  6
#define MENU_HEIGHT (3 * 44 + 2 * 6 + 2 * 8)
static const struct {
    const char *name;
    int mhz, span, mode; /* mode 0: any */
} presets[MENU_ITEMS] = {
    {"Ganzes Band", 2442, 80, UI_BAND}, {"Um Kanal 6", 2437, 80, UI_HOME}, {"WLAN 1", 2412, 40, 0},
    {"WLAN 11", 2462, 40, 0},           {"Zigbee 20", 2450, 16, 0},        {"Demo", 2437, 80, UI_DEMO},
};
static void menu_cell(int k, int *x, int *y) {
    *x = 8 + k % 2 * 115;
    *y = layout().foot - MENU_HEIGHT + 8 + k / 2 * 50;
}

static void press(int x, int y) {
    const layout_t l = layout();
    if (menu) {
        for (int k = 0; k < MENU_ITEMS; k++) {
            int left, top;
            menu_cell(k, &left, &top);
            if (x < left || x >= left + 109 || y < top || y >= top + 44) continue;
            if (presets[k].mode && presets[k].mode != status.mode) {
                status.mode = presets[k].mode; /* so that the range fits right away */
                config.set_mode(status.mode);
            }
            span = presets[k].span;
            clear_history();
            tune(presets[k].mhz, true);
        }
        menu = false;
        dirty = ALL;
    } else if (y >= l.foot) {
        if (x < foot_edge[1]) ui_show((view + 1) % UI_VIEWS);
        else if (x < foot_edge[2]) next_span();
        else if (x < foot_edge[3]) next_step();
        else {
            menu = true;
            dirty = ALL;
        }
    } else if (view != UI_TUNER && view != UI_CONNECTION && y < head_height() && x >= 140) {
        toggle_recording();
    } else if (view == UI_SIGNALS && y >= head_height()) {
        const unsigned k = (unsigned)(y - head_height()) / 54;
        if (k < found_count) {
            tune((int)((found[k].centre_khz + 500) / 1000), true);
            ui_show(UI_SPECTRUM);
        }
    } else if (view == UI_TUNER && y >= l.fall + 44) {
        tune_by(x < config.width / 2 ? -step : step);
    }
}

void ui_touch(bool down, int x, int y) {
    static bool was_down, dragging;
    if (down && !was_down) {
        const layout_t l = layout();
        dragging = !menu && ((view == UI_SPECTRUM && y >= l.trace && y < l.foot) ||
                             (view == UI_TUNER && y >= l.trace && y < l.fall));
        if (!dragging) press(x, y);
    }
    if (down && dragging) tune(view_low() + (x * view_width() + config.width / 2) / config.width, false);
    was_down = down;
}

/* ---- Painting ---- */
static uint8_t trace_y[WIDEST]; /* below the top of the trace, 0 = nothing */
static uint16_t palette[256];

static void make_palette(void) {
    static const uint8_t stops[5][3] = {{0, 0, 0}, {0, 0, 160}, {0, 200, 220}, {255, 230, 0}, {230, 20, 0}};
    for (int v = 0; v < 256; v++) {
        const int k = v * 4 / 256, part = v * 4 - k * 256;
        int c[3];
        for (int j = 0; j < 3; j++) c[j] = stops[k][j] + (stops[k + 1][j] - stops[k][j]) * part / 256;
        palette[v] = RGB(c[0], c[1], c[2]);
    }
}

static void draw_needle(const canvas_t *c, int from, int to) {
    const int x = x_of(frequency);
    gfx_fill(c, x - 2, from, 4, to - from, YELLOW);
    gfx_fill(c, x - 1, from, 2, to - from, NEEDLE);
}

static void prepare_trace(const layout_t *l) {
    static uint8_t levels[GRID];
    for (int k = 0; k < GRID; k++) levels[k] = (uint8_t)(average[k] >> 8);
    for (int x = 0; x < config.width; x++) {
        const int v = column(levels, x, config.width);
        trace_y[x] = v ? (uint8_t)(l->trace_height - 3 - v * (l->trace_height - 6) / 255) : 0;
    }
}
static void draw_trace(const canvas_t *c, const layout_t *l) {
    gfx_fill(c, 0, l->trace, c->width, l->trace_height, YELLOW);
    for (int x = 0; x < c->width; x++) {
        if (!trace_y[x]) continue;
        int from = trace_y[x], to = from;
        if (x && trace_y[x - 1]) {
            /* Reach half way to the neighbour, so that the line stays closed. */
            const int y = (trace_y[x - 1] + trace_y[x]) / 2;
            if (y < from) from = y;
            if (y > to) to = y;
        }
        if (x + 1 < c->width && trace_y[x + 1]) {
            const int y = (trace_y[x + 1] + trace_y[x]) / 2;
            if (y < from) from = y;
            if (y > to) to = y;
        }
        gfx_fill(c, x, l->trace + from, 1, to - from + 2, INK);
    }
    /* Never let invented signals pass for real ones. */
    const char *note = status.mode == UI_DEMO ? "Simulation" : status.mode == UI_OFF ? "Empfang pausiert" : NULL;
    if (note) {
        const int width = gfx_text_width(&font_bold, note) + 8;
        gfx_fill(c, 4, l->trace + 2, width, 18, INK);
        gfx_text(c, &font_bold, 8, l->trace + 11, LEFT, YELLOW, note);
    }
    draw_needle(c, l->trace, l->trace + l->trace_height);
}

static void draw_dial(const canvas_t *c, const layout_t *l) {
    const int top = l->trace + l->trace_height, low = view_low(), width = view_width();
    const int major = width > 40 ? 20 : width > 16 ? 10 : 5, minor = width > 40 ? 5 : 1;
    gfx_fill(c, 0, top, c->width, DIAL_HEIGHT, YELLOW);
    for (int mhz = low; mhz <= low + width; mhz++) {
        if (mhz % minor) continue;
        const int x = x_of(mhz);
        gfx_fill(c, x - (mhz % major ? 0 : 1), top, mhz % major ? 1 : 2, mhz % major ? 4 : 8, INK);
        if (mhz % major || x < 16 || x > c->width - 16 || abs(x - x_of(frequency)) < 20) continue;
        char text[12];
        snprintf(text, sizeof(text), "%d", mhz);
        gfx_text(c, &font_text, x, top + 16, CENTRE, INK, text);
    }
    draw_needle(c, top, top + DIAL_HEIGHT);
}

static void draw_fall(const canvas_t *c, const layout_t *l) {
    for (int y = c->top; y < c->bottom; y++) {
        const uint8_t *from = history + (newest + (y - l->fall) / 2) % rows * columns;
        uint16_t *to = c->pixels + (y - c->top) * c->width;
        for (int k = 0; k < columns; k++)
            for (int j = 0; j < cell; j++) *to++ = palette[from[k]];
    }
    draw_needle(c, l->fall, l->foot);
}

static const char *recording_text(char *text, size_t size) {
    if (refused_at && now - refused_at < 2500) return "Kein Platz";
    if (!status.recording) return "Mitzeichnen";
    const unsigned s = status.recorded_ms / 1000;
    snprintf(text, size, "%s%u:%02u", config.touch ? "Stopp " : "", s / 60 % 1000, s % 60);
    return text;
}

static void channel_text(char *text, size_t size) {
    int channel = (frequency - 2407 + 2) / 5;
    channel = channel < 1 ? 1 : channel > 13 ? 13 : channel;
    snprintf(text, size, config.touch ? "nahe WLAN-Kanal %d" : "nahe Kanal %d", channel);
}

static void draw_recording(const canvas_t *c, int x, int middle) {
    char text[32];
    const char *label = recording_text(text, sizeof(text));
    gfx_fill(c, x, middle - 10, gfx_text_width(&font_bold, label) + 10, 20, INK);
    gfx_text(c, &font_bold, x + 5, middle, LEFT, YELLOW, label);
}

static void draw_head(const canvas_t *c, const layout_t *l) {
    char text[32];
    const int margin = config.touch ? 10 : 8, height = head_height();
    const bool busy = status.recording || (refused_at && now - refused_at < 2500);
    if (view == UI_TUNER) {
        gfx_fill(c, 0, 0, c->width, l->trace, YELLOW);
        snprintf(text, sizeof(text), "%d", frequency);
        gfx_text(c, config.touch ? &font_huge : &font_big, margin - 3, config.touch ? 38 : 31, LEFT, INK, text);
        const int line = config.touch ? 84 : 67;
        if (busy) draw_recording(c, margin, line);
        else gfx_text(c, &font_bold, margin, line, LEFT, INK, "MHz");
        channel_text(text, sizeof(text));
        gfx_text(c, &font_bold, c->width - margin, line, RIGHT, INK, text);
        return;
    }
    const bool spectrum = view == UI_SPECTRUM;
    gfx_fill(c, 0, 0, c->width, spectrum ? l->trace : height, YELLOW);
    const int middle = (spectrum ? l->trace : height) / 2;
    if (spectrum) snprintf(text, sizeof(text), !config.touch && busy ? "%d" : "%d MHz", frequency);
    else snprintf(text, sizeof(text), "%s", view == UI_SIGNALS ? "Signale" : "Verbindung");
    gfx_text(c, spectrum ? &font_head : &font_title, margin, middle, LEFT, INK, text);
    if (config.touch && view == UI_CONNECTION) return;
    if (config.touch) {
        gfx_frame(c, 142, 4, 94, 36, INK);
        gfx_frame(c, 143, 5, 92, 34, INK);
        if (busy) gfx_fill(c, 142, 4, 94, 36, INK);
        gfx_text(c, &font_bold, 189, middle, CENTRE, busy ? YELLOW : INK, recording_text(text, sizeof(text)));
    } else if (busy) {
        draw_recording(c, c->width - 4 - gfx_text_width(&font_bold, recording_text(text, sizeof(text))) - 10, middle);
    }
}

static void draw_tuner_body(const canvas_t *c, const layout_t *l) {
    char text[32];
    const int margin = config.touch ? 10 : 8, right = c->width - margin, top = l->fall;
    gfx_fill(c, 0, top, c->width, l->foot - top, YELLOW);
    const int at = BINS(frequency - GRID_LOW);
    int best = 0;
    for (int g = at ? at - 1 : 0; g <= at + 1 && g < GRID; g++)
        if (average[g] >> 8 > best) best = average[g] >> 8;
    int db = best * LEVEL_RANGE / 255 / 2 - LEVEL_FLOOR / 2;
    if (db < 0) db = 0;
    gfx_text(c, &font_text, margin, top + 11, LEFT, INK, "Pegel");
    if (best) snprintf(text, sizeof(text), "%d dB", db);
    else snprintf(text, sizeof(text), "keiner");
    gfx_text(c, &font_bold, right, top + 11, RIGHT, INK, text);
    gfx_frame(c, margin, top + 22, right - margin, 10, INK);
    gfx_fill(c, margin, top + 22, (right - margin) * db * 2 / 100, 10, INK);
    if (config.touch) {
        const int width = (c->width - 2 * margin - 8) / 2, y = top + 44;
        for (int k = 0; k < 2; k++) {
            const int x = margin + k * (width + 8);
            gfx_frame(c, x, y, width, 44, INK);
            gfx_frame(c, x + 1, y + 1, width - 2, 42, INK);
            snprintf(text, sizeof(text), "%s %d MHz", k ? "+" : "−", step);
            gfx_text(c, &font_bold, x + width / 2, y + 22, CENTRE, INK, text);
        }
        return;
    }
    for (int k = 0; k < 3; k++) {
        static const char *const names[] = {"Ausschnitt", "Schritt", "Bereich"};
        const int y = top + 39 + k * 26;
        gfx_fill(c, margin, y, right - margin, 1, INK);
        gfx_text(c, &font_text, margin, y + 13, LEFT, INK, names[k]);
        if (k == 2) snprintf(text, sizeof(text), "%s", mode_name());
        else snprintf(text, sizeof(text), "%d MHz", k ? step : view_width());
        gfx_text(c, &font_bold, right, y + 13, RIGHT, INK, text);
    }
}

static void draw_signals(const canvas_t *c, const layout_t *l) {
    const int top = head_height(), height = config.touch ? 54 : 52, margin = config.touch ? 10 : 8;
    char text[32];
    gfx_fill(c, 0, top, c->width, l->foot - top, GROUND);
    if (!found_count) {
        const int middle = (top + l->foot) / 2;
        gfx_text(c, &font_text, c->width / 2, middle - 9, CENTRE, MUTED,
                 status.mode == UI_OFF ? "Empfang pausiert." : "Noch kein Signal,");
        if (status.mode != UI_OFF) gfx_text(c, &font_text, c->width / 2, middle + 9, CENTRE, MUTED, "das öfter auftaucht.");
        return;
    }
    for (unsigned k = 0; k < found_count; k++) {
        const signal_t *s = &found[k];
        const int y = top + (int)k * height, right = c->width - margin;
        const unsigned mhz10 = (unsigned)(s->centre_khz + 50) / 100, wide10 = (unsigned)(s->width_khz + 50) / 100;
        snprintf(text, sizeof(text), "%u,%u MHz", mhz10 / 10, mhz10 % 10);
        gfx_text(c, &font_bold, margin, y + 16, LEFT, LIGHT, text);
        snprintf(text, sizeof(text), "%u dB", s->peak / 2u);
        gfx_text(c, &font_bold, right, y + 16, RIGHT, LIGHT, text);
        snprintf(text, sizeof(text), "%u,%u MHz breit", wide10 / 10, wide10 % 10);
        gfx_text(c, &font_text, margin, y + 36, LEFT, MUTED, text);
        snprintf(text, sizeof(text), "%s%" PRIu32 " %%", config.touch ? "belegt " : "", share(s));
        gfx_text(c, &font_text, right, y + 36, RIGHT, MUTED, text);
        gfx_fill(c, 0, y + height - 1, c->width, 1, LINE);
    }
}

static void draw_connection(const canvas_t *c, const layout_t *l) {
    const int top = head_height(), margin = config.touch ? 10 : 8, side = (qr_size + 8) * 4;
    const int left = (c->width - side) / 2, y0 = top + 5;
    gfx_fill(c, 0, top, c->width, l->foot - top, GROUND);
    gfx_fill(c, left, y0, side, side, WHITE);
    for (int y = 0; y < qr_size; y++)
        for (int x = 0; x < qr_size; x++)
            if (qr_rows[y] >> x & 1) gfx_fill(c, left + 16 + x * 4, y0 + 16 + y * 4, 4, 4, INK);
    char count[12];
    snprintf(count, sizeof(count), "%u", status.stations);
    const char *const lines[][2] = {
        {"Name", config.ssid}, {"Passwort", config.password}, {"Adresse", config.address}, {"Verbunden", count}};
    for (int k = 0; k < 4; k++) {
        const int y = y0 + side + 13 + k * 18;
        gfx_text(c, &font_text, margin, y, LEFT, MUTED, lines[k][0]);
        gfx_text(c, &font_bold, c->width - margin, y, RIGHT, LIGHT, lines[k][1]);
    }
}

static void draw_menu(const canvas_t *c, const layout_t *l) {
    const int top = l->foot - MENU_HEIGHT;
    gfx_fill(c, 0, top - 1, c->width, 1, LINE);
    gfx_fill(c, 0, top, c->width, MENU_HEIGHT, GROUND);
    for (int k = 0; k < MENU_ITEMS; k++) {
        int x, y;
        menu_cell(k, &x, &y);
        gfx_frame(c, x, y, 109, 44, EDGE);
        gfx_text(c, &font_bold, x + 54, y + 22, CENTRE, LIGHT, presets[k].name);
    }
}

static void draw_foot(const canvas_t *c, const layout_t *l) {
    char text[24];
    const int height = config.height - l->foot;
    gfx_fill(c, 0, l->foot, c->width, height, INK);
    if (!config.touch) {
        gfx_text(c, &font_bold, 8, l->foot + height / 2, LEFT, YELLOW, "Ansicht");
        if (view == UI_TUNER || view == UI_SPECTRUM) snprintf(text, sizeof(text), "+%d MHz", step);
        else snprintf(text, sizeof(text), "%s", mode_name());
        gfx_text(c, &font_bold, c->width - 8, l->foot + height / 2, RIGHT, YELLOW, text);
        return;
    }
    static const char *const names[] = {"Ansicht", "Ausschnitt", "Schritt", "Bereich"};
    for (int k = 0; k < 4; k++) {
        const int middle = (foot_edge[k] + foot_edge[k + 1]) / 2;
        if (k) gfx_fill(c, foot_edge[k], l->foot, 1, height, LINE);
        if (k == 0) snprintf(text, sizeof(text), "weiter");
        if (k == 1 || k == 2) snprintf(text, sizeof(text), "%d MHz", k == 1 ? view_width() : step);
        if (k == 3) snprintf(text, sizeof(text), "%s", mode_name());
        gfx_text(c, &font_text, middle, l->foot + 14, CENTRE, MUTED, names[k]);
        gfx_text(c, &font_bold, middle, l->foot + 31, CENTRE, LIGHT, text);
    }
}

typedef void (*draw_t)(const canvas_t *c, const layout_t *l);
static void paint(int top, int bottom, draw_t draw, const layout_t *l, uint16_t *pixels, ui_push_t push) {
    for (int y = top; y < bottom; y += UI_STRIP) {
        canvas_t c = {.pixels = pixels, .width = config.width, .top = y, .bottom = y + UI_STRIP};
        if (c.bottom > bottom) c.bottom = bottom;
        draw(&c, l);
        if (menu && c.bottom > l->foot - MENU_HEIGHT - 1 && c.top < l->foot) draw_menu(&c, l);
        push(y, c.bottom - y, pixels);
    }
}

void ui_paint(uint32_t now_ms, uint16_t *pixels, ui_push_t push) {
    now = now_ms;
    if (refused_at && now - refused_at >= 2500) {
        refused_at = 0;
        dirty |= HEAD | FOOT;
    }
    const layout_t l = layout();
    const unsigned what = dirty;
    dirty = 0;
    if (what & HEAD) {
        const bool spectrum = view == UI_TUNER || view == UI_SPECTRUM;
        paint(0, spectrum ? l.trace : head_height(), draw_head, &l, pixels, push);
    }
    if (view == UI_TUNER || view == UI_SPECTRUM) {
        if (what & TRACE) {
            prepare_trace(&l);
            paint(l.trace, l.trace + l.trace_height, draw_trace, &l, pixels, push);
        }
        if (what & DIAL) paint(l.fall - DIAL_HEIGHT, l.fall, draw_dial, &l, pixels, push);
    }
    if (view == UI_SPECTRUM && what & FALL) paint(l.fall, l.foot, draw_fall, &l, pixels, push);
    if (view == UI_TUNER && what & BODY) paint(l.fall, l.foot, draw_tuner_body, &l, pixels, push);
    if (view == UI_SIGNALS && what & BODY) paint(head_height(), l.foot, draw_signals, &l, pixels, push);
    if (view == UI_CONNECTION && what & BODY) paint(head_height(), l.foot, draw_connection, &l, pixels, push);
    if (what & FOOT) paint(l.foot, config.height, draw_foot, &l, pixels, push);
}

bool ui_init(const ui_config_t *c) {
    config = *c;
    cell = config.touch ? 2 : 1;
    columns = config.width / cell;
    view = UI_SPECTRUM;
    const layout_t l = layout();
    rows = (l.foot - l.fall + 1) / 2;
    history = calloc((size_t)rows, (size_t)columns);
    status.mode = UI_HOME;
    make_palette();
    ui_show(UI_TUNER);
    return history != NULL;
}
