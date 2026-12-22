/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "display.h"
#include "board.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include <string.h>

#define INPUT_PERIOD_MS 15
#define PAINT_PERIOD_MS 90
#define STATE_PERIOD_MS 250

static const char *TAG = "display";

typedef struct {
    uint16_t centre_mhz, mode;
    uint8_t bins[SPECTRUM_BINS];
} message_t;
static QueueHandle_t queue;
static SemaphoreHandle_t bus; /* a mutex: lends the waiting task's priority */
static display_config_t source;
static uint16_t *pixels;

static uint32_t now_ms(void) {
    return (uint32_t)(esp_timer_get_time() / 1000);
}

static void push(int y, int height, uint16_t *part) {
    xSemaphoreTake(bus, portMAX_DELAY);
    board_push(y, height, part);
    xSemaphoreGive(bus);
}

static void read_input(void) {
    static bool down;
    static int differ; /* readings in a row that say otherwise */
    bool left, right;
    int x = 0, y = 0;
    board_buttons(&left, &right);
    ui_key(keys_update(left, right, now_ms()));
    if (!board_has_touch) return;
    /* The first contact is inexact and a sliding finger may lose it briefly. */
    const bool reading = board_touch(&x, &y);
    differ = reading == down ? 0 : differ + 1;
    if (differ == 2) {
        down = reading;
        differ = 0;
        if (!down) ui_touch(false, 0, 0);
    }
    if (down && reading) ui_touch(true, x, y);
}

static void display_task(void *unused) {
    static message_t message;
    static signal_t list[SIGNALS_MAX];
    uint32_t painted = 0, asked = 0;
    ui_paint(now_ms(), pixels, push);
    board_light(true); /* only now, so that nobody sees the random start picture */
    for (;;) {
        while (xQueueReceive(queue, &message, pdMS_TO_TICKS(INPUT_PERIOD_MS)) == pdTRUE) {
            ui_spectrum(message.bins, message.centre_mhz, message.mode);
            if (!uxQueueMessagesWaiting(queue)) break;
        }
        read_input();
        const uint32_t now = now_ms();
        if (now - asked >= STATE_PERIOD_MS) {
            asked = now;
            ui_status_t status;
            const unsigned count = source.read(&status, list);
            ui_status(&status);
            ui_signals(list, count, now);
        }
        if (now - painted >= PAINT_PERIOD_MS) {
            painted = now;
            ui_paint(now, pixels, push);
        }
    }
}

void display_start(const display_config_t *config) {
    source = *config;
    const ui_config_t ui = {
        .width = board_width, .height = board_height, .touch = board_has_touch,
        .ssid = config->ssid, .password = config->password, .address = config->address,
        .set_mode = config->set_mode, .record = config->record,
    };
    bus = xSemaphoreCreateMutex();
    if (!bus) abort();
    /* Without a display the browser page still works. */
    if (!board_init() || !ui_init(&ui) || !(pixels = board_alloc(UI_STRIP))) {
        ESP_LOGE(TAG, "no display");
        return;
    }
    queue = xQueueCreate(2, sizeof(message_t));
    if (!queue || xTaskCreate(display_task, "display", 4096, NULL, 2, NULL) != pdPASS) abort();
}

void display_spectrum(const uint8_t bins[SPECTRUM_BINS], unsigned centre_mhz, int mode) {
    static message_t message;
    if (!queue) return;
    message.centre_mhz = (uint16_t)centre_mhz;
    message.mode = (uint16_t)mode;
    memcpy(message.bins, bins, sizeof(message.bins));
    xQueueSend(queue, &message, 0);
}

void display_hold(void) {
    xSemaphoreTake(bus, portMAX_DELAY);
}
void display_release(void) {
    xSemaphoreGive(bus);
}
