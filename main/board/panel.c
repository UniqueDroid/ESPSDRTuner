/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "panel.h"
#include "board.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#define SET_COLUMNS 0x2a
#define SET_ROWS    0x2b
#define WRITE       0x2c

static const char *TAG = "panel";
static esp_lcd_panel_io_handle_t panel;
static SemaphoreHandle_t sent;

bool panel_sent(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *event, void *unused) {
    BaseType_t woken = pdFALSE;
    xSemaphoreGiveFromISR(sent, &woken);
    return woken == pdTRUE;
}

void panel_prepare(void) {
    sent = xSemaphoreCreateBinary();
    if (!sent) abort();
}

static esp_err_t set_range(int command, int first, int last) {
    const uint8_t data[] = {first >> 8, first & 255, last >> 8, last & 255};
    return esp_lcd_panel_io_tx_param(panel, command, data, sizeof(data));
}

esp_err_t panel_setup(esp_lcd_panel_io_handle_t io, const panel_command_t *list, size_t count, int first_column) {
    panel = io;
    for (size_t k = 0; k < count; k++) {
        ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, list[k].command, list[k].data, list[k].length), TAG,
                            "command 0x%02x", list[k].command);
        if (list[k].wait_ms) vTaskDelay(pdMS_TO_TICKS(list[k].wait_ms));
    }
    return set_range(SET_COLUMNS, first_column, first_column + board_width - 1);
}

uint16_t *board_alloc(int rows) {
    return heap_caps_aligned_alloc(64, (size_t)(board_width * rows) * 2, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
}

void board_push(int y, int height, uint16_t *pixels) {
    const int count = board_width * height;
    for (int k = 0; k < count; k++) pixels[k] = __builtin_bswap16(pixels[k]); /* the panel wants the high byte first */
    if (set_range(SET_ROWS, y, y + height - 1) == ESP_OK &&
        esp_lcd_panel_io_tx_color(panel, WRITE, pixels, (size_t)count * 2) == ESP_OK)
        xSemaphoreTake(sent, portMAX_DELAY);
}
