/* SPDX-License-Identifier: GPL-3.0-or-later
 * Records radio samples while the board's own access point keeps a phone
 * connected. Serves one page with the live spectrum, the list of signals, the
 * waterfall recorder and the Wi-Fi test that measures both at once. The board's
 * own display shows the same (see display.h). */
#include <inttypes.h>
#include <stdatomic.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_event.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_partition.h"
#include "esp_random.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "nvs_flash.h"

#include "demo.h"
#include "display.h"
#include "recorder.h"
#include "signals.h"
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

/* Chosen by the page or on the display. HOP leaves the access point's channel for a moment. */
typedef enum { MODE_OFF, MODE_HOME, MODE_HOP, MODE_DEMO, MODE_COUNT } capture_mode_t;
static atomic_int capture_mode = MODE_HOME;

static httpd_handle_t server;
static EventGroupHandle_t events;
#define ROC_DONE BIT0
static uint32_t boot_id;
static atomic_uint stations, station_drops;
static unsigned captures, capture_errors, hops, hop_errors, skipped, last_capture_us;

/* Guards the recorder and the list of signals. */
static SemaphoreHandle_t data_lock;
static const esp_partition_t *storage;

/* Binary message: 'S', channel, mode, 0, then the bins (see spectrum.h). */
static uint8_t frame[4 + SPECTRUM_BINS];
static char stats[320];
static atomic_bool frame_busy, stats_busy;

extern const char page_start[] asm("_binary_index_html_start");
extern const char page_end[] asm("_binary_index_html_end");
extern const char saira_start[] asm("_binary_Saira_woff2_start");
extern const char saira_end[] asm("_binary_Saira_woff2_end");
extern const char saira_wide_start[] asm("_binary_SairaWide_woff2_start");
extern const char saira_wide_end[] asm("_binary_SairaWide_woff2_end");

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
    static uint8_t bins[SPECTRUM_BINS];
    const uint32_t *words;
    uint32_t elapsed_us = 0;
    if (mode == MODE_DEMO) {
        demo_fill(snapshot_buffer(), SAMPLES);
        words = snapshot_buffer();
    } else {
        display_hold();
        const bool ok = snapshot_capture(SAMPLES, &words, &elapsed_us);
        display_release();
        if (!ok) {
            capture_errors++;
            return;
        }
    }
    captures++;
    last_capture_us = elapsed_us;
    spectrum_compute(words, SAMPLES, bins);
    const unsigned centre_mhz = 2407u + 5u * channel;
    const uint32_t now_ms = (uint32_t)(esp_timer_get_time() / 1000);
    xSemaphoreTake(data_lock, portMAX_DELAY);
    signals_add(bins, centre_mhz, now_ms);
    recorder_add(centre_mhz, mode == MODE_DEMO, now_ms, bins);
    xSemaphoreGive(data_lock);
    display_spectrum(bins, centre_mhz, mode);
    if (atomic_load(&frame_busy)) {
        skipped++;
        return;
    }
    frame[0] = 'S';
    frame[1] = channel;
    frame[2] = (uint8_t)mode;
    memcpy(frame + 4, bins, sizeof(bins));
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
    int previous = MODE_OFF;
    TickType_t wake = xTaskGetTickCount();
    int64_t stats_at = 0;
    for (;;) {
        int mode = atomic_load(&capture_mode);
        if ((mode == MODE_DEMO) != (previous == MODE_DEMO)) {
            /* Never mix simulated and real signals in one list. */
            xSemaphoreTake(data_lock, portMAX_DELAY);
            signals_clear();
            xSemaphoreGive(data_lock);
        }
        previous = mode;
        if (mode == MODE_DEMO) capture_and_queue((DEMO_CENTRE_MHZ - 2407) / 5, mode);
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

static esp_err_t serve_font(httpd_req_t *request) {
    const bool wide = request->user_ctx != NULL;
    const char *start = wide ? saira_wide_start : saira_start, *end = wide ? saira_wide_end : saira_end;
    httpd_resp_set_type(request, "font/woff2");
    httpd_resp_set_hdr(request, "Cache-Control", "max-age=604800");
    return httpd_resp_send(request, start, end - start);
}

/* Binary message: 'L', length, 0, 0, time in ms, then the entries (see signals.h). */
static esp_err_t send_signals(httpd_req_t *request) {
    static struct {
        uint8_t type, count, reserved[2];
        uint32_t now_ms;
        signal_t list[SIGNALS_MAX];
    } reply = {.type = 'L'};
    xSemaphoreTake(data_lock, portMAX_DELAY);
    reply.count = (uint8_t)signals_list(reply.list);
    reply.now_ms = (uint32_t)(esp_timer_get_time() / 1000);
    xSemaphoreGive(data_lock);
    httpd_ws_frame_t message = {
        .type = HTTPD_WS_TYPE_BINARY,
        .payload = (uint8_t *)&reply,
        .len = offsetof(__typeof__(reply), list) + reply.count * sizeof(signal_t),
    };
    return httpd_ws_send_frame(request, &message);
}

static esp_err_t serve_recordings(httpd_req_t *request) {
    static recording_t list[RECORDER_MAX];
    recording_t running;
    uint32_t room = 0;
    char text[160];
    xSemaphoreTake(data_lock, portMAX_DELAY);
    unsigned count = recorder_list(list);
    bool active = recorder_running(&running, &room);
    if (!active) room = recorder_room();
    xSemaphoreGive(data_lock);
    httpd_resp_set_type(request, "application/json");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    snprintf(text, sizeof(text), "{\"room\":%" PRIu32 ",\"running\":", room);
    esp_err_t error = httpd_resp_sendstr_chunk(request, text);
    if (active)
        snprintf(text, sizeof(text), "{\"id\":%" PRIu32 ",\"frames\":%" PRIu32 ",\"ms\":%" PRIu32 "},\"list\":[",
                 running.id, running.frames, running.ms);
    else
        snprintf(text, sizeof(text), "null,\"list\":[");
    if (error == ESP_OK) error = httpd_resp_sendstr_chunk(request, text);
    for (unsigned k = 0; k < count && error == ESP_OK; k++) {
        snprintf(text, sizeof(text),
                 "%s{\"id\":%" PRIu32 ",\"started\":%" PRIu64 ",\"frames\":%" PRIu32 ",\"ms\":%" PRIu32 "}",
                 k ? "," : "", list[k].id, list[k].started, list[k].frames, list[k].ms);
        error = httpd_resp_sendstr_chunk(request, text);
    }
    if (error == ESP_OK) error = httpd_resp_sendstr_chunk(request, "]}");
    return error == ESP_OK ? httpd_resp_sendstr_chunk(request, NULL) : error;
}

/* Number behind key in the query of the address, 0 if missing. */
static uint64_t query_number(httpd_req_t *request, const char *key) {
    char query[64], value[24];
    if (httpd_req_get_url_query_str(request, query, sizeof(query)) != ESP_OK ||
        httpd_query_key_value(query, key, value, sizeof(value)) != ESP_OK)
        return 0;
    return strtoull(value, NULL, 10);
}

static esp_err_t answer(httpd_req_t *request, bool ok) {
    if (!ok) httpd_resp_set_status(request, "409 Conflict");
    return httpd_resp_sendstr(request, ok ? "ok" : "failed");
}

static esp_err_t start_recording(httpd_req_t *request) {
    uint64_t started = query_number(request, "t");
    xSemaphoreTake(data_lock, portMAX_DELAY);
    bool ok = recorder_start(started);
    xSemaphoreGive(data_lock);
    return answer(request, ok);
}

static esp_err_t stop_recording(httpd_req_t *request) {
    xSemaphoreTake(data_lock, portMAX_DELAY);
    recorder_stop();
    xSemaphoreGive(data_lock);
    return answer(request, true);
}

static esp_err_t delete_recording(httpd_req_t *request) {
    uint32_t id = (uint32_t)query_number(request, "id");
    xSemaphoreTake(data_lock, portMAX_DELAY);
    bool ok = recorder_delete(id);
    xSemaphoreGive(data_lock);
    return answer(request, ok);
}

/* All frames of one recording as binary data (see recorder_frame_t). Only this
 * task deletes recordings, so the data cannot change while it is being sent. */
static esp_err_t serve_recording(httpd_req_t *request) {
    static recording_t list[RECORDER_MAX];
    static recorder_frame_t frames[8];
    uint32_t id = (uint32_t)query_number(request, "id");
    xSemaphoreTake(data_lock, portMAX_DELAY);
    unsigned count = recorder_list(list), k = 0;
    xSemaphoreGive(data_lock);
    while (k < count && list[k].id != id) k++;
    if (k == count) return httpd_resp_send_404(request);
    httpd_resp_set_type(request, "application/octet-stream");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    for (uint32_t first = 0; first < list[k].frames;) {
        uint32_t n = list[k].frames - first < 8 ? list[k].frames - first : 8;
        if (!recorder_read(&list[k], first, frames, n) ||
            httpd_resp_send_chunk(request, (const char *)frames, (ssize_t)(n * sizeof(*frames))) != ESP_OK)
            return ESP_FAIL;
        first += n;
    }
    return httpd_resp_send_chunk(request, NULL, 0);
}

/* Text messages: "p<number>" is echoed for latency, "m<0..3>" picks a mode,
 * "l" asks for the list of signals and "c" clears it. */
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
    if (text[0] == 'l' && !text[1]) return send_signals(request);
    if (text[0] == 'c' && !text[1]) {
        xSemaphoreTake(data_lock, portMAX_DELAY);
        signals_clear();
        xSemaphoreGive(data_lock);
    }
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
    config.max_uri_handlers = 10;
    config.lru_purge_enable = true;
    config.stack_size = 6144;
    ESP_ERROR_CHECK(httpd_start(&server, &config));
    const httpd_uri_t page = {.uri = "/", .method = HTTP_GET, .handler = serve_page};
    const httpd_uri_t socket = {.uri = "/ws", .method = HTTP_GET, .handler = serve_socket, .is_websocket = true};
    const httpd_uri_t others[] = {
        {.uri = "/saira.woff2", .method = HTTP_GET, .handler = serve_font},
        {.uri = "/saira-wide.woff2", .method = HTTP_GET, .handler = serve_font, .user_ctx = "wide"},
        {.uri = "/recordings", .method = HTTP_GET, .handler = serve_recordings},
        {.uri = "/recording", .method = HTTP_GET, .handler = serve_recording},
        {.uri = "/recording", .method = HTTP_DELETE, .handler = delete_recording},
        {.uri = "/start", .method = HTTP_POST, .handler = start_recording},
        {.uri = "/stop", .method = HTTP_POST, .handler = stop_recording},
    };
    ESP_ERROR_CHECK(httpd_register_uri_handler(server, &page));
    ESP_ERROR_CHECK(httpd_register_uri_handler(server, &socket));
    for (size_t k = 0; k < sizeof(others) / sizeof(*others); k++)
        ESP_ERROR_CHECK(httpd_register_uri_handler(server, &others[k]));
}

static bool storage_read(uint32_t offset, void *data, size_t length) {
    return esp_partition_read(storage, offset, data, length) == ESP_OK;
}
static bool storage_write(uint32_t offset, const void *data, size_t length) {
    return esp_partition_write(storage, offset, data, length) == ESP_OK;
}
static bool storage_erase(uint32_t offset) {
    return esp_partition_erase_range(storage, offset, RECORDER_SECTOR) == ESP_OK;
}

/* Without the partition everything but the recorder still works. */
static void start_recorder(void) {
    static recorder_flash_t flash = {.read = storage_read, .write = storage_write, .erase = storage_erase};
    storage = esp_partition_find_first(ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_ANY, "recordings");
    if (!storage) {
        ESP_LOGE(TAG, "no partition for recordings");
        return;
    }
    flash.size = storage->size;
    if (!recorder_init(&flash)) ESP_LOGE(TAG, "recordings are unreadable");
}

static void set_mode(int mode) {
    atomic_store(&capture_mode, mode);
}
static bool record(bool start) {
    bool ok = true;
    xSemaphoreTake(data_lock, portMAX_DELAY);
    if (start) ok = recorder_start(0); /* the board does not know the time of day */
    else recorder_stop();
    xSemaphoreGive(data_lock);
    return ok;
}
static unsigned read_state(ui_status_t *status, signal_t list[SIGNALS_MAX]) {
    recording_t running = {0};
    uint32_t room;
    status->mode = atomic_load(&capture_mode);
    status->stations = atomic_load(&stations);
    xSemaphoreTake(data_lock, portMAX_DELAY);
    const unsigned count = signals_list(list);
    status->recording = recorder_running(&running, &room);
    xSemaphoreGive(data_lock);
    status->recorded_ms = running.ms;
    return count;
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
    data_lock = xSemaphoreCreateMutex();
    if (!events || !data_lock) abort();
    start_recorder();
    start_wifi();
    start_server();
    display_start(&(display_config_t){
        .ssid = AP_SSID, .password = AP_PASSWORD, .address = "192.168.4.1",
        .set_mode = set_mode, .record = record, .read = read_state,
    });
    /* Below the server (5) and Wi-Fi, so that the spectrum never delays them. */
    if (xTaskCreate(capture_task, "capture", 4096, NULL, 3, NULL) != pdPASS) abort();
    ESP_LOGI(TAG, "Wi-Fi \"%s\", page at http://192.168.4.1", AP_SSID);
}
