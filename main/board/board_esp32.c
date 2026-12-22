/* SPDX-License-Identifier: GPL-3.0-or-later
 * CYD 2.8" (ESP32-2432S028R): 240 x 320 pixels and resistive touch, each on
 * its own SPI bus. The board is sold with an ILI9341 or, with a second USB
 * socket, with an ST7789. The driver asks the display which one it is. */
#include "board.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_check.h"
#include "esp_lcd_io_spi.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "panel.h"

#define LIGHT       21
#define BUTTON      0
#define TOUCH_DOWN  36 /* low while a finger is down, has its own pull-up */

const int board_width = 240, board_height = 320;
const bool board_has_touch = true;
static const char *TAG = "board";
static spi_device_handle_t touch;

static const panel_command_t start_ili9341[] = {
    {0x01, 0, 120, {0}},      /* there is no reset pin */
    {0xcf, 3, 0, {0x00, 0xc1, 0x30}},
    {0xed, 4, 0, {0x64, 0x03, 0x12, 0x81}},
    {0xe8, 3, 0, {0x85, 0x00, 0x78}},
    {0xcb, 5, 0, {0x39, 0x2c, 0x00, 0x34, 0x02}},
    {0xf7, 1, 0, {0x20}},
    {0xea, 2, 0, {0x00, 0x00}},
    {0xc0, 1, 0, {0x23}},     /* voltages */
    {0xc1, 1, 0, {0x10}},
    {0xc5, 2, 0, {0x3e, 0x28}},
    {0xc7, 1, 0, {0x86}},
    {0x36, 1, 0, {0x48}},     /* upright, USB socket at the bottom, BGR */
    {0x3a, 1, 0, {0x55}},     /* 16 bits per pixel */
    {0xb1, 2, 0, {0x00, 0x13}}, /* 100 Hz */
    {0xb6, 3, 0, {0x08, 0x82, 0x27}},
    {0xf2, 1, 0, {0x00}},
    {0x26, 1, 0, {0x01}},
    {0xe0, 14, 0, {0x0f, 0x31, 0x2b, 0x0c, 0x0e, 0x08, 0x4e, 0xf1, 0x37, 0x07, 0x10, 0x03, 0x0e, 0x09}},
    {0xe1, 14, 0, {0x00, 0x0e, 0x14, 0x03, 0x11, 0x07, 0x31, 0xc1, 0x48, 0x08, 0x0f, 0x0c, 0x31, 0x36}},
    {0x11, 0, 120, {0}},      /* wake up */
    {0x29, 0, 0, {0}},        /* display on */
};
static const panel_command_t start_st7789[] = {
    {0x01, 0, 120, {0}},
    {0x11, 0, 120, {0}},
    {0x36, 1, 0, {0x08}},     /* the same direction and colours as above */
    {0x3a, 1, 0, {0x55}},
    {0x20, 0, 0, {0}},        /* not inverted */
    {0x29, 0, 0, {0}},
};

/* The answer to "read display ID" starts one clock late. */
static bool is_st7789(esp_lcd_panel_io_handle_t io) {
    uint8_t id[4] = {0};
    if (esp_lcd_panel_io_rx_param(io, 0x04, id, sizeof(id)) != ESP_OK) return false;
    return (uint8_t)(id[0] << 1 | id[1] >> 7) == 0x85;
}

static esp_err_t start_display(void) {
    const spi_bus_config_t bus = {
        .mosi_io_num = 13, .miso_io_num = 12, .sclk_io_num = 14, .quadwp_io_num = -1, .quadhd_io_num = -1,
        .max_transfer_sz = 240 * 32 * 2,
    };
    ESP_RETURN_ON_ERROR(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO), TAG, "display bus");
    esp_lcd_panel_io_spi_config_t config = {
        .cs_gpio_num = 15, .dc_gpio_num = 2, .pclk_hz = 8000000, .trans_queue_depth = 4,
        .lcd_cmd_bits = 8, .lcd_param_bits = 8,
    };
    /* Reading is only specified for slow clocks, so ask before speeding up. */
    esp_lcd_panel_io_handle_t io;
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &config, &io), TAG, "display");
    const bool st7789 = is_st7789(io);
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_del(io), TAG, "display");
    ESP_LOGI(TAG, "display controller: %s", st7789 ? "ST7789" : "ILI9341");
    config.pclk_hz = 40000000;
    config.on_color_trans_done = panel_sent;
    ESP_RETURN_ON_ERROR(esp_lcd_new_panel_io_spi((esp_lcd_spi_bus_handle_t)SPI2_HOST, &config, &io), TAG, "display");
    if (st7789) return panel_setup(io, start_st7789, sizeof(start_st7789) / sizeof(*start_st7789), 0);
    return panel_setup(io, start_ili9341, sizeof(start_ili9341) / sizeof(*start_ili9341), 0);
}

static esp_err_t start_touch(void) {
    const spi_bus_config_t bus = {
        .mosi_io_num = 32, .miso_io_num = 39, .sclk_io_num = 25, .quadwp_io_num = -1, .quadhd_io_num = -1,
    };
    const spi_device_interface_config_t device = {.clock_speed_hz = 2000000, .spics_io_num = 33, .queue_size = 1};
    ESP_RETURN_ON_ERROR(spi_bus_initialize(SPI3_HOST, &bus, SPI_DMA_DISABLED), TAG, "touch bus");
    return spi_bus_add_device(SPI3_HOST, &device, &touch);
}

bool board_init(void) {
    const gpio_config_t light = {.pin_bit_mask = BIT64(LIGHT), .mode = GPIO_MODE_OUTPUT};
    const gpio_config_t button = {
        .pin_bit_mask = BIT64(BUTTON), .mode = GPIO_MODE_INPUT, .pull_up_en = GPIO_PULLUP_ENABLE};
    const gpio_config_t pen = {.pin_bit_mask = BIT64(TOUCH_DOWN), .mode = GPIO_MODE_INPUT};
    if (gpio_config(&light) != ESP_OK || gpio_config(&button) != ESP_OK || gpio_config(&pen) != ESP_OK) return false;
    board_light(false);
    panel_prepare();
    if (start_touch() != ESP_OK) touch = NULL; /* the picture alone is still useful */
    return start_display() == ESP_OK;
}

void board_light(bool on) {
    gpio_set_level(LIGHT, on);
}

void board_buttons(bool *left, bool *right) {
    *left = !gpio_get_level(BUTTON);
    *right = false;
}

/* One 12-bit value of the XPT2046. */
static int measure(uint8_t command) {
    spi_transaction_t t = {
        .flags = SPI_TRANS_USE_TXDATA | SPI_TRANS_USE_RXDATA, .length = 24, .tx_data = {command, 0, 0}};
    if (spi_device_polling_transmit(touch, &t) != ESP_OK) return 0;
    return (t.rx_data[1] << 8 | t.rx_data[2]) >> 3 & 4095;
}
static int middle_of_three(uint8_t command) {
    const int a = measure(command), b = measure(command), c = measure(command);
    return a > b ? (b > c ? b : a > c ? c : a) : (a > c ? a : b > c ? c : b);
}
static int scale(int value, int from, int to, int size) {
    const int at = (value - from) * size / (to - from);
    return at < 0 ? 0 : at >= size ? size - 1 : at;
}

/* The typical range of these boards, exact enough for buttons of 44 pixels. */
bool board_touch(int *x, int *y) {
    if (!touch || gpio_get_level(TOUCH_DOWN)) return false;
    measure(0x91); /* the first value after power-down is not reliable */
    const int across = middle_of_three(0xd1), down = middle_of_three(0x91);
    measure(0x90); /* power down, so that the pen signal works again */
    if (gpio_get_level(TOUCH_DOWN)) return false; /* lifted meanwhile */
    *x = board_width - 1 - scale(across, 240, 3800, board_width);
    *y = scale(down, 200, 3700, board_height);
    return true;
}
