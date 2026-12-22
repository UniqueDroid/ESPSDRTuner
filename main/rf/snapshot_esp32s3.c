/* SPDX-License-Identifier: GPL-3.0-or-later
 * ESP32-S3 snapshot capture. Register sequence taken from ESP-SDR
 * (https://github.com/ESPARGOS/esp-sdr, main/targets/esp32s3/receiver.c). */
#include "snapshot.h"
#include "esp_attr.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "heap_memory_layout.h"
#include "soc/soc.h"

/* The dump engine writes here; keep the heap out. */
SOC_RESERVE_MEMORY_REGION(0x3fcd0000, 0x3fce0000, rf_dump);

#define DUMP_CTRL  0x60033d5cu
#define DUMP_LANES 0x60033d90u
#define SRAM_OWNER 0x600c101cu
#define SENTINEL   0xa5a0055au
#define TIMEOUT_US 2000

static uint32_t *const samples = (uint32_t *)0x3fcd0000;
static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;

static bool IRAM_ATTR dump(unsigned n, uint32_t *elapsed_us) {
    portENTER_CRITICAL(&lock);
    uint32_t owner = REG_READ(SRAM_OWNER), lanes = REG_READ(DUMP_LANES);
    REG_WRITE(DUMP_CTRL, 0);
    REG_WRITE(DUMP_LANES, (1u << 6) | (2u << 12) | (3u << 18));
    REG_WRITE(SRAM_OWNER, (owner & ~15u) | 4u);
    uint32_t ctrl = BIT(31) | n;
    REG_WRITE(DUMP_CTRL, ctrl);
    int64_t start = esp_timer_get_time();
    REG_WRITE(DUMP_CTRL, ctrl | BIT(19));
    REG_WRITE(DUMP_CTRL, ctrl);
    while (!(REG_READ(DUMP_CTRL) & BIT(18)) && esp_timer_get_time() - start < TIMEOUT_US) {}
    bool done = REG_READ(DUMP_CTRL) & BIT(18);
    *elapsed_us = (uint32_t)(esp_timer_get_time() - start);
    REG_WRITE(DUMP_CTRL, 0);
    REG_WRITE(SRAM_OWNER, owner);
    REG_WRITE(DUMP_LANES, lanes);
    portEXIT_CRITICAL(&lock);
    return done;
}

uint32_t *snapshot_buffer(void) {
    return samples;
}

bool snapshot_capture(unsigned n, const uint32_t **words, uint32_t *elapsed_us) {
    if (!n || n > SNAPSHOT_MAX_SAMPLES) return false;
    for (unsigned j = 0; j < n; j++) samples[j] = SENTINEL;
    if (!dump(n, elapsed_us)) return false;
    for (unsigned j = 0; j < n; j++)
        if (samples[j] == SENTINEL) return false;
    *words = samples;
    return true;
}
