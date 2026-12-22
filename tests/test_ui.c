/* SPDX-License-Identifier: GPL-3.0-or-later
 * Drives both displays through all views with the simulated receiver. With a
 * directory as argument it also saves every view as a picture (PPM). */
#include "demo.h"
#include "keys.h"
#include "ui.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static uint16_t screen[320][240], strip[240 * UI_STRIP];
static int width, painted, mode, records;
static bool room = true;
static const char *directory;

static void push(int y, int height, uint16_t *pixels) {
    assert(height >= 1 && height <= UI_STRIP && y >= 0 && y + height <= 320);
    for (int k = 0; k < height; k++) memcpy(screen[y + k], pixels + k * width, (size_t)width * 2);
    painted += height;
}
static void set_mode(int to) {
    mode = to;
}
static bool record(bool start) {
    if (start && !room) return false;
    records += start ? 1 : -1;
    return true;
}
static void status(uint32_t recorded_ms) {
    ui_status(&(ui_status_t){.mode = mode, .stations = 1, .recording = records, .recorded_ms = recorded_ms});
}
static int paint(uint32_t now) {
    painted = 0;
    ui_paint(now, strip, push);
    return painted;
}
static void save(const char *name) {
    if (!directory) return;
    char path[256];
    snprintf(path, sizeof(path), "%s/%d-%s.ppm", directory, width, name);
    FILE *f = fopen(path, "wb");
    assert(f);
    fprintf(f, "P6 %d 320 255\n", width);
    for (int y = 0; y < 320; y++)
        for (int x = 0; x < width; x++) {
            const uint16_t p = screen[y][x];
            fputc((p >> 11) * 255 / 31, f);
            fputc((p >> 5 & 63) * 255 / 63, f);
            fputc((p & 31) * 255 / 31, f);
        }
    fclose(f);
}
/* Column of the needle in a row of the trace. */
static int needle(int y) {
    for (int x = 0; x < width; x++)
        if (screen[y][x] == (0xc7 >> 3 << 11 | 0x1c >> 2 << 5 | 0x0c >> 3)) return x;
    return -1;
}
static void tap(int x, int y) {
    ui_touch(true, x, y);
    ui_touch(false, 0, 0);
}
static void receive(uint32_t *now, int spectra) {
    static uint32_t words[4096];
    static uint8_t bins[SPECTRUM_BINS];
    static signal_t list[SIGNALS_MAX];
    for (int k = 0; k < spectra; k++, *now += 50) {
        demo_fill(words, 4096);
        spectrum_compute(words, 4096, bins);
        signals_add(bins, DEMO_CENTRE_MHZ, *now);
        ui_spectrum(bins, mode == UI_BAND ? k & 1 ? 2472 : 2412 : DEMO_CENTRE_MHZ, mode);
    }
    ui_signals(list, signals_list(list), *now);
}

static void test_keys(void) {
    uint32_t t = 1000;
    assert(keys_update(true, false, t) == KEY_NONE);
    assert(keys_update(false, false, t += 100) == KEY_LEFT);
    assert(keys_update(true, false, t += 100) == KEY_NONE);
    assert(keys_update(true, false, t += KEY_LONG_MS) == KEY_LEFT_LONG);
    assert(keys_update(true, false, t += 1000) == KEY_NONE);
    assert(keys_update(false, false, t += 20) == KEY_NONE);
    /* A single press on the right counts once no second one can follow. */
    assert(keys_update(false, true, t += 100) == KEY_NONE);
    assert(keys_update(false, false, t += 50) == KEY_NONE);
    assert(keys_update(false, false, t += KEY_TWICE_MS) == KEY_RIGHT);
    assert(keys_update(false, false, t += 1000) == KEY_NONE);
    keys_update(false, true, t += 100);
    keys_update(false, false, t += 50);
    assert(keys_update(false, true, t += 50) == KEY_NONE);
    assert(keys_update(false, false, t += 50) == KEY_RIGHT_TWICE);
    assert(keys_update(false, false, t += 1000) == KEY_NONE);
    keys_update(false, true, t += 100);
    assert(keys_update(false, true, t += KEY_LONG_MS) == KEY_RIGHT_LONG);
    assert(keys_update(false, false, t += 50) == KEY_NONE);
    /* Both together, however unevenly they are pressed and released. */
    keys_update(true, false, t += 100);
    assert(keys_update(true, true, t += 30) == KEY_BOTH);
    assert(keys_update(false, true, t += 700) == KEY_NONE);
    assert(keys_update(false, false, t += 30) == KEY_NONE);
    assert(keys_update(false, false, t += 1000) == KEY_NONE);
}

static void test_display(bool touch) {
    uint32_t now = 1000;
    width = touch ? 240 : 170;
    mode = UI_DEMO;
    signals_clear();
    const ui_config_t config = {
        .width = width, .height = 320, .touch = touch, .set_mode = set_mode, .record = record,
        .ssid = "ESP-SDR-Tuner", .password = "espsdr2026", .address = "192.168.4.1",
    };
    assert(ui_init(&config));
    status(0);
    assert(paint(now) == 320);
    assert(paint(now) == 0); /* nothing changed, nothing sent */
    save("0-leer");
    receive(&now, 200);
    paint(now);
    save("1-tuner");

    /* The needle follows the frequency and wraps at both ends of the range. */
    const int row = touch ? 110 : 90;
    const int middle = needle(row);
    assert(middle > width / 2 - 4 && middle < width / 2 + 4);
    ui_key(KEY_RIGHT);
    paint(now);
    assert(needle(row) > middle);
    ui_key(KEY_RIGHT_TWICE);
    ui_key(KEY_RIGHT_TWICE);
    paint(now);
    assert(needle(row) < middle);
    ui_key(KEY_RIGHT);
    for (int k = 0; k < 41; k++) ui_key(KEY_RIGHT);
    paint(now);
    assert(needle(row) >= 0 && needle(row) < 4);
    ui_key(KEY_RIGHT_TWICE);
    paint(now);
    assert(needle(row) > width - 5);
    for (int k = 0; k < 40; k++) ui_key(KEY_RIGHT_TWICE);

    ui_key(KEY_LEFT);
    assert(paint(now) == 320);
    save("2-spektrum");
    ui_key(KEY_LEFT_LONG);
    receive(&now, 200);
    paint(now);
    save("2-spektrum-40");
    ui_key(KEY_LEFT_LONG);
    receive(&now, 60);
    paint(now);
    save("2-spektrum-16");
    ui_key(KEY_LEFT_LONG);
    ui_key(KEY_BOTH);
    assert(records == 1);
    status(83000);
    receive(&now, 100);
    paint(now);
    save("2-aufnahme");
    ui_key(KEY_BOTH);
    assert(records == 0);
    status(0);
    room = false;
    ui_key(KEY_BOTH);
    paint(now);
    save("2-voll");
    room = true;
    paint(now += 3000);
    assert(paint(now) == 0);

    ui_key(KEY_LEFT);
    receive(&now, 20);
    paint(now);
    save("3-signale");
    ui_key(KEY_LEFT);
    paint(now);
    save("4-verbindung");
    ui_key(KEY_LEFT);
    ui_key(KEY_LEFT);

    if (!touch) {
        ui_key(KEY_LEFT);
        ui_key(KEY_RIGHT); /* the next range: from Demo to channel 6 */
        assert(mode == UI_HOME);
        ui_key(KEY_LEFT_LONG);
        ui_key(KEY_LEFT_LONG);
        ui_key(KEY_LEFT_LONG);
        return;
    }
    paint(now);
    tap(60, 100);
    paint(now);
    assert(needle(60) > 56 && needle(60) < 64);
    ui_touch(true, 100, 200); /* dragging goes on outside the trace */
    ui_touch(true, 200, 300);
    ui_touch(false, 0, 0);
    paint(now);
    assert(needle(60) > 196 && needle(60) < 204);
    tap(190, 20);
    assert(records == 1);
    tap(190, 20);
    assert(records == 0);
    tap(210, 300);
    paint(now);
    save("5-menue");
    tap(40, 140); /* the whole band */
    assert(mode == UI_BAND);
    status(0);
    receive(&now, 40);
    paint(now);
    save("5-band");
    tap(20, 300);
    paint(now);
    tap(100, 60); /* the first signal, 2420 MHz */
    paint(now);
    save("5-signal");
    assert(needle(60) > 0);
    ui_show(UI_TUNER);
    paint(now);
    const int before = needle(row);
    tap(180, 250);
    paint(now);
    assert(needle(row) > before);
}

int main(int count, char **arguments) {
    if (count > 1) directory = arguments[1];
    test_keys();
    test_display(false);
    test_display(true);
    puts("ui: ok");
}
