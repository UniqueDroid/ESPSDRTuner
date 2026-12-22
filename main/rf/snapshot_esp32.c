/* SPDX-License-Identifier: GPL-3.0-or-later
 * ESP32 snapshot capture. Register sequence taken from ESP-SDR
 * (https://github.com/ESPARGOS/esp-sdr, main/targets/esp32/receiver.c). */
#include "snapshot.h"
#include "esp_attr.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "heap_memory_layout.h"
#include "soc/dport_access.h"
#include "soc/dport_reg.h"
#include "soc/soc.h"

/* The dump engine writes here; keep the heap out. */
SOC_RESERVE_MEMORY_REGION(0x3ffe8000, 0x3fff8000, rf_dump);

#define DUMP_CTRL    0x60033d90u
#define DUMP_STATUS  0x60033d94u
#define DUMP_BYTES   0x60033dc4u
#define ADC_CTRL     0x3ff460a0u
#define ADC_ON_FORCE (BIT(9) | BIT(8))
#define SENTINEL     0xa55aa55au
#define TIMEOUT_US   2000

static uint32_t *const samples = (uint32_t *)0x3ffe8000;
static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;

static bool IRAM_ATTR dump(unsigned n, uint32_t *elapsed_us) {
    portENTER_CRITICAL(&lock);
    REG_WRITE(DUMP_CTRL, 0);
    uint32_t adc_on = DPORT_REG_READ(ADC_CTRL) & ADC_ON_FORCE;
    DPORT_REG_WRITE(ADC_CTRL, DPORT_REG_READ(ADC_CTRL) | ADC_ON_FORCE);
    esp_rom_delay_us(2);
    uint32_t owner = DPORT_REG_READ(DPORT_IRAM_DRAM_AHB_SEL_REG);
    uint32_t byte_select = REG_READ(DUMP_BYTES);
    DPORT_REG_WRITE(DPORT_IRAM_DRAM_AHB_SEL_REG,
                    (owner & ~DPORT_MAC_DUMP_MODE_M) | (3u << DPORT_MAC_DUMP_MODE_S));
    REG_WRITE(DUMP_BYTES, 0x03020100);
    REG_WRITE(DUMP_CTRL, n | BIT(31));
    int64_t start = esp_timer_get_time();
    REG_SET_BIT(DUMP_CTRL, BIT(19));
    REG_CLR_BIT(DUMP_CTRL, BIT(19));
    while (!(REG_READ(DUMP_CTRL) & BIT(18)) && esp_timer_get_time() - start < TIMEOUT_US) {}
    uint32_t result = REG_READ(DUMP_CTRL), status = REG_READ(DUMP_STATUS);
    *elapsed_us = (uint32_t)(esp_timer_get_time() - start);
    REG_WRITE(DUMP_CTRL, 0);
    esp_rom_delay_us(10);
    DPORT_REG_WRITE(DPORT_IRAM_DRAM_AHB_SEL_REG, owner);
    REG_WRITE(DUMP_BYTES, byte_select);
    DPORT_REG_WRITE(ADC_CTRL, (DPORT_REG_READ(ADC_CTRL) & ~ADC_ON_FORCE) | adc_on);
    portEXIT_CRITICAL(&lock);
    return (result & BIT(18)) && (status & 0x7fff) == n;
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
