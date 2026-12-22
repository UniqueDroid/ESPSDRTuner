/* SPDX-License-Identifier: GPL-3.0-or-later
 * The part of the display driver that both boards share. */
#pragma once
#include "esp_err.h"
#include "esp_lcd_panel_io.h"
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t command, length, wait_ms;
    uint8_t data[14];
} panel_command_t;

/* For the transfer-done callback of the bus. */
bool panel_sent(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *event, void *unused);
void panel_prepare(void);
esp_err_t panel_setup(esp_lcd_panel_io_handle_t io, const panel_command_t *list, size_t count, int first_column);
