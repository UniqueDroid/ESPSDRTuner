/* SPDX-License-Identifier: GPL-3.0-or-later
 * LilyGO T-Display S3: ST7789V with 170 x 320 pixels on an 8-bit bus and two
 * buttons. Pins and start sequence from the maker's factory example
 * (https://github.com/Xinyuan-LilyGO/T-Display-S3). */
#include "board.h"
#include "driver/gpio.h"
#include "esp_check.h"
#include "esp_lcd_io_i80.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "panel.h"

#define POWER 15
#define LIGHT 38
#define RESET 5
#define READ  9
#define BUTTON_LEFT  0
#define BUTTON_RIGHT 14
#define FIRST_COLUMN 35 /* the glass shows the middle of the controller's 240 columns */

const int board_width = 170, board_height = 320;
const bool board_has_touch = false;
static const char *TAG = "board";

static const panel_command_t start[] = {
    {0x11, 0, 120, {0}},      /* wake up */
    {0x36, 1, 0, {0x00}},     /* upright, USB socket at the bottom, RGB */
    {0x3a, 1, 0, {0x05}},     /* 16 bits per pixel */
    {0xb2, 5, 0, {0x0b, 0x0b, 0x00, 0x33, 0x33}},
    {0xb7, 1, 0, {0x75}},
    {0xbb, 1, 0, {0x28}},
    {0xc0, 1, 0, {0x2c}},
    {0xc2, 1, 0, {0x01}},
    {0xc3, 1, 0, {0x1f}},
    {0xc6, 1, 0, {0x13}},
    {0xd0, 2, 0, {0xa4, 0xa1}},
    {0xd6, 1, 0, {0xa1}},
    {0xe0, 14, 0, {0xf0, 0x05, 0x0a, 0x06, 0x06, 0x03, 0x2b, 0x32, 0x43, 0x36, 0x11, 0x10, 0x2b, 0x32}},
    {0xe1, 14, 0, {0xf0, 0x08, 0x0c, 0x0b, 0x09, 0x24, 0x2b, 0x22, 0x43, 0x38, 0x15, 0x16, 0x2f, 0x37}},
    {0x21, 0, 0, {0}},        /* this glass needs inverted colours */
    {0x29, 0, 0, {0}},        /* display on */
};

bool board_init(void) {
    const gpio_config_t outputs = {
        .pin_bit_mask = BIT64(POWER) | BIT64(LIGHT) | BIT64(RESET) | BIT64(READ),
        .mode = GPIO_MODE_OUTPUT,
    };
    const gpio_config_t inputs = {
        .pin_bit_mask = BIT64(BUTTON_LEFT) | BIT64(BUTTON_RIGHT),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    ESP_RETURN_ON_FALSE(gpio_config(&outputs) == ESP_OK && gpio_config(&inputs) == ESP_OK, false, TAG, "pins");
    board_light(false);
    gpio_set_level(POWER, 1);
    gpio_set_level(READ, 1);
    gpio_set_level(RESET, 0);
    vTaskDelay(pdMS_TO_TICKS(20));
    gpio_set_level(RESET, 1);
    vTaskDelay(pdMS_TO_TICKS(120));

    panel_prepare();
    esp_lcd_i80_bus_handle_t bus;
    const esp_lcd_i80_bus_config_t bus_config = {
        .dc_gpio_num = 7,
        .wr_gpio_num = 8,
        .clk_src = LCD_CLK_SRC_DEFAULT,
        .data_gpio_nums = {39, 40, 41, 42, 45, 46, 47, 48},
        .bus_width = 8,
        .max_transfer_bytes = 170 * 32 * 2,
    };
    ESP_RETURN_ON_FALSE(esp_lcd_new_i80_bus(&bus_config, &bus) == ESP_OK, false, TAG, "display bus");
    esp_lcd_panel_io_handle_t io;
    const esp_lcd_panel_io_i80_config_t io_config = {
        .cs_gpio_num = 6,
        .pclk_hz = 16000000,
        .trans_queue_depth = 4,
        .on_color_trans_done = panel_sent,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .dc_levels = {.dc_data_level = 1},
    };
    ESP_RETURN_ON_FALSE(esp_lcd_new_panel_io_i80(bus, &io_config, &io) == ESP_OK, false, TAG, "display");
    return panel_setup(io, start, sizeof(start) / sizeof(*start), FIRST_COLUMN) == ESP_OK;
}

void board_light(bool on) {
    gpio_set_level(LIGHT, on);
}

void board_buttons(bool *left, bool *right) {
    *left = !gpio_get_level(BUTTON_LEFT);
    *right = !gpio_get_level(BUTTON_RIGHT);
}

bool board_touch(int *x, int *y) {
    return false;
}
