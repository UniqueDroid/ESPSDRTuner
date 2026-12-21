/* SPDX-License-Identifier: GPL-3.0-or-later
 * Step 1: can the ESP32 record radio samples while its own access point keeps
 * a phone connected? Serves a page that shows the spectrum and measures both. */
#include <inttypes.h>
#include <stdatomic.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"
#include "nvs_flash.h"

#include "snapshot.h"
#include "spectrum.h"

#define AP_SSID         "ESP-SDR-Tuner"
#define AP_PASSWORD     "espsdr2026"
#define AP_CHANNEL      6
#define AP_MAX_CLIENTS  4
#define SOCKETS         7
#define SAMPLES         4096
#define FRAME_PERIOD_MS 50
#define HOP_PERIOD_MS   150
#define HOP_DWELL_MS    20
#define HOP_SETTLE_MS   8

static const char *TAG = "tuner";

/* Chosen by the page. HOP leaves the access point's channel for a moment. */
typedef enum { MODE_OFF, MODE_HOME, MODE_HOP, MODE_COUNT } capture_mode_t;
static atomic_int capture_mode = MODE_OFF;

static httpd_handle_t server;
static EventGroupHandle_t events;
#define ROC_DONE BIT0
static uint32_t boot_id;
static atomic_uint stations, station_drops;
static unsigned captures, capture_errors, hops, hop_errors, skipped, last_capture_us;

/* Binary message: 'S', channel, mode, 0, then the bins (see spectrum.h). */
static uint8_t frame[4 + SPECTRUM_BINS];
static char stats[320];
static atomic_bool frame_busy, stats_busy;

extern const char page_start[] asm("_binary_index_html_start");
extern const char page_end[] asm("_binary_index_html_end");

static void send_to_all(httpd_ws_type_t type, const void *data, size_t length) {
    int fds[SOCKETS];
    size_t count = SOCKETS;
    if (httpd_get_client_list(server, &count, fds) != ESP_OK) return;
    httpd_ws_frame_t message = {.type = type, .payload = (uint8_t *)data, .len = length};
    for (size_t k = 0; k < count; k++)
        if (httpd_ws_get_fd_info(server, fds[k]) == HTTPD_WS_CLIENT_WEBSOCKET &&
            httpd_ws_send_frame_async(server, fds[k], &message) != ESP_OK)
            httpd_sess_trigger_close(server, fds[k]);
}

/* These run in the server task, so they never interleave with a reply. */
static void send_frame(void *unused) {
    send_to_all(HTTPD_WS_TYPE_BINARY, frame, sizeof(frame));
    atomic_store(&frame_busy, false);
}
static void send_stats(void *unused) {
    send_to_all(HTTPD_WS_TYPE_TEXT, stats, strlen(stats));
    atomic_store(&stats_busy, false);
}

static void queue_stats(void) {
    if (atomic_load(&stats_busy)) return;
    snprintf(stats, sizeof(stats),
             "{\"boot\":%" PRIu32 ",\"reset\":%d,\"chip\":\"%s\",\"up\":%" PRIu32 ",\"mode\":%d,\"heap\":%" PRIu32
             ",\"min\":%" PRIu32 ",\"sta\":%u,\"drops\":%u,\"cap\":%u,\"err\":%u,\"us\":%u,\"hop\":%u,"
             "\"hoperr\":%u,\"skip\":%u}",
             boot_id, (int)esp_reset_reason(), CONFIG_IDF_TARGET, (uint32_t)(esp_timer_get_time() / 1000),
             atomic_load(&capture_mode), esp_get_free_heap_size(), esp_get_minimum_free_heap_size(),
             atomic_load(&stations), atomic_load(&station_drops), captures, capture_errors, last_capture_us,
             hops, hop_errors, skipped);
    atomic_store(&stats_busy, true);
    if (httpd_queue_work(server, send_stats, NULL) != ESP_OK) atomic_store(&stats_busy, false);
}

static void capture_and_queue(uint8_t channel, int mode) {
    const uint32_t *words;
    uint32_t elapsed_us = 0;
    if (!snapshot_capture(SAMPLES, &words, &elapsed_us)) {
        capture_errors++;
        return;
    }
    captures++;
    last_capture_us = elapsed_us;
    if (atomic_load(&frame_busy)) {
        skipped++;
        return;
    }
    frame[0] = 'S';
    frame[1] = channel;
    frame[2] = (uint8_t)mode;
    spectrum_compute(words, SAMPLES, frame + 4);
    atomic_store(&frame_busy, true);
    if (httpd_queue_work(server, send_frame, NULL) != ESP_OK) atomic_store(&frame_busy, false);
}

/* Visit another channel through the Wi-Fi driver. It keeps the access point's
 * traffic back meanwhile and returns to the home channel by itself. */
static void capture_away(uint8_t channel) {
    wifi_roc_req_t request = {
        .ifx = WIFI_IF_STA,
        .type = WIFI_ROC_REQ,
        .channel = channel,
        .sec_channel = WIFI_SECOND_CHAN_NONE,
        .wait_time_ms = HOP_DWELL_MS,
    };
    xEventGroupClearBits(events, ROC_DONE);
    esp_err_t error = esp_wifi_remain_on_channel(&request);
    if (error != ESP_OK) {
        if (!hop_errors++) ESP_LOGW(TAG, "remain on channel %u: %s", channel, esp_err_to_name(error));
        return;
    }
    vTaskDelay(pdMS_TO_TICKS(HOP_SETTLE_MS));
    bool early = xEventGroupGetBits(events) & ROC_DONE;
    if (!early) capture_and_queue(channel, MODE_HOP);
    if (early || !(xEventGroupWaitBits(events, ROC_DONE, pdTRUE, pdTRUE, pdMS_TO_TICKS(500)) & ROC_DONE))
        hop_errors++;
    else
        hops++;
}

static void capture_task(void *unused) {
    /* 80 MHz wide views around channels 1 and 13 cover the whole 2.4 GHz band. */
    static const uint8_t away[] = {1, 13};
    unsigned next = 0;
    TickType_t wake = xTaskGetTickCount();
    int64_t stats_at = 0;
    for (;;) {
        int mode = atomic_load(&capture_mode);
        if (mode == MODE_HOME) capture_and_queue(AP_CHANNEL, mode);
        if (mode == MODE_HOP) capture_away(away[next++ % 2]);
        if (esp_timer_get_time() >= stats_at) {
            queue_stats();
            stats_at = esp_timer_get_time() + 1000000;
        }
        /* xTaskDelayUntil would catch up in a burst after a slow hop. */
        TickType_t period = pdMS_TO_TICKS(mode == MODE_HOP ? HOP_PERIOD_MS : FRAME_PERIOD_MS);
        TickType_t used = xTaskGetTickCount() - wake;
        vTaskDelay(used < period ? period - used : 1);
        wake = xTaskGetTickCount();
    }
}

static esp_err_t serve_page(httpd_req_t *request) {
    httpd_resp_set_type(request, "text/html; charset=utf-8");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    return httpd_resp_send(request, page_start, page_end - page_start - 1);
}

/* Text messages: "p<number>" is echoed for latency, "m<0..2>" picks a mode. */
static esp_err_t serve_socket(httpd_req_t *request) {
    if (request->method == HTTP_GET) return ESP_OK; /* handshake finished */
    uint8_t text[16] = {0};
    httpd_ws_frame_t message = {.payload = text};
    esp_err_t error = httpd_ws_recv_frame(request, &message, sizeof(text) - 1);
    if (error != ESP_OK) return error;
    if (message.type != HTTPD_WS_TYPE_TEXT) return ESP_OK;
    if (text[0] == 'p') return httpd_ws_send_frame(request, &message);
    if (text[0] == 'm' && text[1] >= '0' && text[1] < '0' + MODE_COUNT && !text[2])
        atomic_store(&capture_mode, text[1] - '0');
    return ESP_OK;
}

static void on_wifi(void *unused, esp_event_base_t base, int32_t id, void *data) {
    if (id == WIFI_EVENT_AP_STACONNECTED) atomic_fetch_add(&stations, 1);
    if (id == WIFI_EVENT_AP_STADISCONNECTED) {
        atomic_fetch_sub(&stations, 1);
        atomic_fetch_add(&station_drops, 1);
    }
    if (id == WIFI_EVENT_ROC_DONE) xEventGroupSetBits(events, ROC_DONE);
}

static void start_wifi(void) {
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_ap();
    esp_netif_create_default_wifi_sta(); /* only used to visit other channels */
    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&init));
    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_wifi, NULL));
    wifi_config_t ap = {
        .ap = {
            .ssid = AP_SSID,
            .ssid_len = strlen(AP_SSID),
            .password = AP_PASSWORD,
            .channel = AP_CHANNEL,
            .authmode = WIFI_AUTH_WPA2_PSK,
            .max_connection = AP_MAX_CLIENTS,
        },
    };
    ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_RAM));
    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_APSTA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap));
    ESP_ERROR_CHECK(esp_wifi_start());
    ESP_ERROR_CHECK(esp_wifi_set_ps(WIFI_PS_NONE));
}

static void start_server(void) {
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.max_open_sockets = SOCKETS;
    config.lru_purge_enable = true;
    config.stack_size = 6144;
    ESP_ERROR_CHECK(httpd_start(&server, &config));
    const httpd_uri_t page = {.uri = "/", .method = HTTP_GET, .handler = serve_page};
    const httpd_uri_t socket = {.uri = "/ws", .method = HTTP_GET, .handler = serve_socket, .is_websocket = true};
    ESP_ERROR_CHECK(httpd_register_uri_handler(server, &page));
    ESP_ERROR_CHECK(httpd_register_uri_handler(server, &socket));
}

void app_main(void) {
    esp_err_t error = nvs_flash_init();
    if (error == ESP_ERR_NVS_NO_FREE_PAGES || error == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        error = nvs_flash_init();
    }
    ESP_ERROR_CHECK(error);
    boot_id = esp_random();
    events = xEventGroupCreate();
    if (!events) abort();
    start_wifi();
    start_server();
    /* Below the server (5) and Wi-Fi, so that the spectrum never delays them. */
    if (xTaskCreate(capture_task, "capture", 4096, NULL, 3, NULL) != pdPASS) abort();
    ESP_LOGI(TAG, "Wi-Fi \"%s\", page at http://192.168.4.1", AP_SSID);
}
