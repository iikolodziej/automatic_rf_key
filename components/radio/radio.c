#include "radio.h"
#include <string.h>
#include "driver/rmt_tx.h"
#include "driver/rmt_rx.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

enum { RESOLUTION = 1000000, BLOCK = 48 };
typedef struct {
    rmt_symbol_word_t data[BLOCK];
    size_t count;
    bool last;
} rx_block_t;

static struct {
    int tx, rx;
    radio_status_t status;
    QueueHandle_t queue;
    volatile bool overrun;
    rmt_symbol_word_t rx_words[BLOCK];
    rmt_symbol_word_t tx_words[RF_MAX_PAIRS * RF_MAX_REPEATS];
    analyzer_t analyzer;
} radio;

static esp_err_t finish(esp_err_t result)
{
    esp_err_t standby = cc_sleep();
    if (standby != ESP_OK) {
        // Best effort to stop a failed TX even if MARCSTATE could not be read.
        cc_info_t ignored;
        if (cc_probe(&ignored) == ESP_OK) cc_sleep();
    }
    if (result == ESP_OK) result = standby;
    radio.status.last_error = result;
    radio.status.ready = result == ESP_OK;
    return result;
}

esp_err_t radio_init(const cc_bus_t *pins, int tx_gpio, int rx_gpio)
{
    radio.tx = tx_gpio;
    radio.rx = rx_gpio;
    radio.queue = xQueueCreate(8, sizeof(rx_block_t));
    if (!radio.queue) return radio.status.last_error = ESP_ERR_NO_MEM;
    esp_err_t err = cc_init(pins);
    if (err != ESP_OK) return radio.status.last_error = err;
    return radio_probe();
}

radio_status_t radio_status(void)
{
    return radio.status;
}

esp_err_t radio_probe(void)
{
    if (!radio.queue) return ESP_ERR_INVALID_STATE;
    radio.status.chip = (cc_info_t){0};
    esp_err_t err = cc_probe(&radio.status.chip);
    if (err == ESP_OK) return finish(ESP_OK);
    radio.status.ready = false;
    return radio.status.last_error = err;
}

esp_err_t radio_sleep(void)
{
    if (!radio.status.ready) return ESP_ERR_INVALID_STATE;
    return finish(ESP_OK);
}

static esp_err_t transmit(const rf_profile_t *p, const rf_frame_t *frame)
{
    rmt_channel_handle_t chan = NULL;
    rmt_encoder_handle_t encoder = NULL;
    rmt_tx_channel_config_t cfg = {.clk_src = RMT_CLK_SRC_DEFAULT, .gpio_num = radio.tx,
        .resolution_hz = RESOLUTION, .mem_block_symbols = BLOCK, .trans_queue_depth = 1};
    rmt_copy_encoder_config_t copy = {};
    rmt_transmit_config_t job = {0};
    size_t count = 0;
    for (unsigned r = 0; r < p->repeat; ++r) {
        for (size_t i = 0; i < frame->count; ++i) {
            radio.tx_words[count++] = (rmt_symbol_word_t){
                .level0 = 1, .duration0 = frame->pairs[i].high_us,
                .level1 = 0, .duration1 = frame->pairs[i].low_us};
        }
    }

    esp_err_t err = rmt_new_tx_channel(&cfg, &chan);
    if (err == ESP_OK) err = rmt_new_copy_encoder(&copy, &encoder);
    if (err == ESP_OK) err = rmt_enable(chan);
    bool enabled = err == ESP_OK;
    if (enabled) err = cc_start(true);
    if (err == ESP_OK)
        err = rmt_transmit(chan, encoder, radio.tx_words, count * sizeof(*radio.tx_words), &job);
    // Upper bound 145 * 800 us * 6 = 696 ms. FreeRTOS waits on a completion event.
    if (err == ESP_OK) err = rmt_tx_wait_all_done(chan, 850);
    if (enabled) {
        // Stop the RF carrier before releasing the GDO0 drive, also on timeout.
        esp_err_t idle = cc_idle();
        esp_err_t stopped = rmt_disable(chan);
        if (err == ESP_OK) err = idle;
        if (err == ESP_OK) err = stopped;
    }
    if (chan) {
        esp_err_t released = rmt_del_channel(chan);
        if (err == ESP_OK) err = released;
    }
    if (encoder) {
        esp_err_t released = rmt_del_encoder(encoder);
        if (err == ESP_OK) err = released;
    }
    return err;
}

esp_err_t radio_send(const rf_profile_t *profile)
{
    rf_frame_t frame;
    if (!rf_encode(profile, &frame)) return ESP_ERR_NOT_SUPPORTED;
    if (!radio.status.ready) return ESP_ERR_INVALID_STATE;
    esp_err_t err = cc_configure(profile);
    if (err == ESP_OK) err = transmit(profile, &frame);
    return finish(err);
}

static bool received(rmt_channel_handle_t chan, const rmt_rx_done_event_data_t *evt, void *ctx)
{
    // Partial RX reuses the driver buffer immediately. Never enqueue its pointer.
    BaseType_t wake = pdFALSE;
    rx_block_t block = {.count = evt->num_symbols, .last = evt->flags.is_last};
    if (block.count > BLOCK) {
        radio.overrun = true;
        return false;
    }
    memcpy(block.data, evt->received_symbols, block.count * sizeof(*block.data));
    if (xQueueSendFromISR(radio.queue, &block, &wake) != pdTRUE) radio.overrun = true;
    return wake == pdTRUE;
}

static esp_err_t sample(radio_report_t *report)
{
    int rssi;
    esp_err_t err = cc_rssi(&rssi);
    if (err != ESP_OK) return err;
    if (!report->samples || rssi > report->peak_half_dbm) report->peak_half_dbm = rssi;
    ++report->samples;
    return ESP_OK;
}

static esp_err_t capture(rmt_channel_handle_t chan, const rf_profile_t *p,
                         unsigned seconds, radio_report_t *report)
{
    rmt_receive_config_t cfg = {.signal_range_min_ns = 1000,
        .signal_range_max_ns = (uint32_t)p->unit_us * 6000, .flags.en_partial_rx = true};
    analyzer_init(&radio.analyzer, p);
    radio.overrun = false;
    xQueueReset(radio.queue);
    int64_t end = esp_timer_get_time() + seconds * 1000000LL;
    int64_t next_sample = 0;
    bool arm = true;
    while (esp_timer_get_time() < end) {
        if (arm) {
            esp_err_t err = rmt_receive(chan, radio.rx_words, sizeof radio.rx_words, &cfg);
            if (err != ESP_OK) return err;
            arm = false;
        }
        if (radio.overrun) return ESP_ERR_NO_MEM;
        if (esp_timer_get_time() >= next_sample) {
            esp_err_t err = sample(report);
            if (err != ESP_OK) return err;
            next_sample = esp_timer_get_time() + 20000;
        }
        rx_block_t block;
        if (xQueueReceive(radio.queue, &block, pdMS_TO_TICKS(20)) == pdTRUE) {
            for (size_t i = 0; i < block.count; ++i) {
                rmt_symbol_word_t s = block.data[i];
                analyzer_pulse(&radio.analyzer, s.level0, s.duration0);
                analyzer_pulse(&radio.analyzer, s.level1, s.duration1);
            }
            if (block.last) {
                analyzer_gap(&radio.analyzer);
                arm = true;
            }
        }
    }
    report->stats = radio.analyzer.stats;
    return radio.overrun ? ESP_ERR_NO_MEM : ESP_OK;
}

esp_err_t radio_receive(const rf_profile_t *profile, unsigned seconds, radio_report_t *report)
{
    if (!report || seconds > 10 || !rf_valid(profile)) return ESP_ERR_INVALID_ARG;
    if (!radio.status.ready) return ESP_ERR_INVALID_STATE;
    *report = (radio_report_t){0};
    esp_err_t err = cc_configure(profile);
    if (err == ESP_OK) err = cc_start(false);
    if (err != ESP_OK) return finish(err);
    vTaskDelay(pdMS_TO_TICKS(5)); // allow RX gain and RSSI to settle
    if (!seconds) return finish(sample(report));

    rmt_channel_handle_t chan = NULL;
    rmt_rx_channel_config_t cfg = {.clk_src = RMT_CLK_SRC_DEFAULT, .gpio_num = radio.rx,
        .resolution_hz = RESOLUTION, .mem_block_symbols = BLOCK};
    rmt_rx_event_callbacks_t cb = {.on_recv_done = received};
    err = rmt_new_rx_channel(&cfg, &chan);
    if (err == ESP_OK) err = rmt_rx_register_event_callbacks(chan, &cb, NULL);
    if (err == ESP_OK) err = rmt_enable(chan);
    if (err == ESP_OK) {
        err = capture(chan, profile, seconds, report);
        esp_err_t stopped = rmt_disable(chan);
        if (err == ESP_OK) err = stopped;
    }
    if (chan) {
        esp_err_t released = rmt_del_channel(chan);
        if (err == ESP_OK) err = released;
    }
    return finish(err);
}
