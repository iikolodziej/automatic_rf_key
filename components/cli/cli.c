#include "cli.h"
#include "line.h"
#include "power_manager.h"
#include "storage.h"
#include "radio.h"
#include "esp_app_desc.h"
#include "esp_sleep.h"
#include "driver/usb_serial_jtag.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include <stdio.h>
#include <inttypes.h>
#include <stdarg.h>
#include <string.h>

static profiles_t profiles;
static SemaphoreHandle_t lock;
static esp_err_t nvs_state;
static esp_err_t button_result = ESP_ERR_NOT_FOUND;

static void output(const char *text)
{
    usb_serial_jtag_write_bytes(text, strlen(text), pdMS_TO_TICKS(100));
}

static void print_line(const char *format, ...) __attribute__((format(printf, 1, 2)));
static void print_line(const char *format, ...)
{
    char buffer[256];
    va_list ap;
    va_start(ap, format);
    vsnprintf(buffer, sizeof buffer, format, ap);
    va_end(ap);
    output(buffer);
    output("\r\n");
}

static void help(void)
{
    output("help | status | probe | profiles | show N\r\n"
           "create N key=value ... | set N key=value ... | delete N\r\n"
           "  N=1..4 name=ASCII hz=433150000..434690000 mod=ook|ask|fsk\r\n"
           "  proto=lab|ev1527|rolling id=0..1048575 us=200..800\r\n"
           "  repeat=1..6 cmd=0..15 button=0..4 (0=off)\r\n"
           "  ev1527: set id explicitly, OOK and nonzero id/cmd; rolling: no TX\r\n"
           "ref N | rssi N | diag N seconds(1..10) | tx N\r\n"
           "sleep radio|light|deep | defaults CONFIRM\r\n");
}

static void show(unsigned i)
{
    const rf_profile_t *p = &profiles.slots[i];
    if (!p->active) {
        print_line("%u empty", i + 1);
        return;
    }
    print_line("%u name=%s hz=%" PRIu32 " mod=%s proto=%s id=%" PRIu32
               " us=%u repeat=%u cmd=%u button=%u", i + 1, p->name, p->hz,
               rf_mod_name(p->mod), rf_protocol_name(p->protocol), p->id,
               p->unit_us, p->repeat, p->command, p->button);
}

static void stats(const rf_stats_t *s)
{
    unsigned duty = s->total_us ? (unsigned)(1000ULL * s->high_us / s->total_us) : 0;
    print_line("pulses=%" PRIu32 " min_us=%u max_us=%u total_us=%" PRIu32
               " high=%u.%u%% bursts=%" PRIu32 " repeats=%" PRIu32
               " lab_matches=%" PRIu32 " truncated=%" PRIu32,
               s->pulses, s->min_us, s->max_us, s->total_us, duty / 10, duty % 10,
               s->bursts, s->repeats, s->references, s->truncated);
}

static esp_err_t save(const profiles_t *next)
{
    esp_err_t err = storage_save(next);
    if (err == ESP_OK) {
        profiles = *next;
        nvs_state = ESP_OK;
    }
    return err;
}

static esp_err_t request_sleep(const char *mode)
{
    bool deep = !strcmp(mode, "deep");
    bool radio_only = !strcmp(mode, "radio");
    if (!radio_only && !deep && strcmp(mode, "light")) return ESP_ERR_INVALID_ARG;
    if (!radio_only && !power_has_buttons()) return ESP_ERR_NOT_SUPPORTED;
    esp_err_t err = radio_sleep();
    if (err != ESP_OK || radio_only) return err;
    output("Sleeping. Wake by button, then reconnect USB.\r\n");
    usb_serial_jtag_wait_tx_done(pdMS_TO_TICKS(100));
    return power_sleep(deep);
}

static esp_err_t execute(int argc, const char **argv)
{
    const char *op = argv[0];
    if (!strcmp(op, "help") && argc == 1) {
        help();
        return ESP_OK;
    }
    if (!strcmp(op, "status") && argc == 1) {
        radio_status_t s = radio_status();
        print_line("fw=%s target=esp32c6 radio=%s part=%02x version=%02x last=%s",
                   esp_app_get_description()->version, s.ready ? "sleep" : "fault",
                   s.chip.part, s.chip.version, esp_err_to_name(s.last_error));
        print_line("nvs=%s buttons=%s last_button=%s wake=%d", esp_err_to_name(nvs_state),
                   power_has_buttons() ? "on" : "off", esp_err_to_name(button_result),
                   (int)esp_sleep_get_wakeup_cause());
        return ESP_OK;
    }
    if (!strcmp(op, "probe") && argc == 1) {
        esp_err_t err = radio_probe();
        cc_info_t chip = radio_status().chip;
        if (err == ESP_OK) print_line("part=%02x version=%02x SPI readback OK", chip.part, chip.version);
        return err;
    }
    if (!strcmp(op, "sleep") && argc == 2) return request_sleep(argv[1]);
    if (!strcmp(op, "defaults") && argc == 2 && !strcmp(argv[1], "CONFIRM")) {
        profiles_t next;
        profiles_defaults(&next);
        return save(&next);
    }
    if (nvs_state != ESP_OK) return nvs_state;
    if (!strcmp(op, "profiles") && argc == 1) {
        for (unsigned i = 0; i < PROFILE_COUNT; ++i) show(i);
        return ESP_OK;
    }

    uint32_t slot;
    if (argc < 2 || !parse_uint(argv[1], PROFILE_COUNT, &slot) || !slot)
        return ESP_ERR_INVALID_ARG;
    --slot;
    if (!strcmp(op, "show") && argc == 2) {
        show(slot);
        return ESP_OK;
    }
    if (!strcmp(op, "create") || !strcmp(op, "set") || !strcmp(op, "delete")) {
        profiles_t next = profiles;
        bool ok = !strcmp(op, "delete") ?
            (argc == 2 && profiles_delete(&next, slot)) :
            profiles_edit(&next, slot, !strcmp(op, "create"), argc - 2, argv + 2);
        return ok ? save(&next) : ESP_ERR_INVALID_ARG;
    }

    const rf_profile_t *p = &profiles.slots[slot];
    if (!p->active) return ESP_ERR_NOT_FOUND;
    if (!strcmp(op, "ref") && argc == 2) {
        if (p->protocol != RF_LAB) return ESP_ERR_NOT_SUPPORTED;
        rf_stats_t result;
        analyzer_reference(p, &result);
        stats(&result);
        return ESP_OK;
    }
    if (!strcmp(op, "tx") && argc == 2) {
        power_led(true);
        esp_err_t err = radio_send(p);
        power_led(false);
        return err;
    }
    uint32_t seconds = 0;
    if (!strcmp(op, "diag") && argc == 3) {
        if (!parse_uint(argv[2], 10, &seconds) || !seconds) return ESP_ERR_INVALID_ARG;
    } else if (strcmp(op, "rssi") || argc != 2) {
        return ESP_ERR_INVALID_ARG;
    }
    radio_report_t report;
    power_led(true);
    esp_err_t err = radio_receive(p, seconds, &report);
    power_led(false);
    if (err == ESP_OK) {
        int value = report.peak_half_dbm;
        int magnitude = value < 0 ? -value : value;
        print_line("peak_rssi=%s%d.%d dBm samples=%u", value < 0 ? "-" : "",
                   magnitude / 2, (magnitude % 2) * 5, report.samples);
        if (seconds) stats(&report.stats);
    }
    return err;
}

void cli_button(unsigned button)
{
    // Do not queue a gate operation behind an ongoing diagnostic or NVS write.
    if (xSemaphoreTake(lock, 0) != pdTRUE) return;
    const rf_profile_t *p = nvs_state == ESP_OK ? profiles_button(&profiles, button) : NULL;
    if (p) {
        power_led(true);
        button_result = radio_send(p);
        power_led(false);
    } else {
        button_result = ESP_ERR_NOT_FOUND;
    }
    xSemaphoreGive(lock);
}

esp_err_t cli_init(void)
{
    lock = xSemaphoreCreateMutex();
    if (!lock) return ESP_ERR_NO_MEM;
    nvs_state = storage_load(&profiles);
    usb_serial_jtag_driver_config_t cfg = {.rx_buffer_size = 512, .tx_buffer_size = 2048};
    return usb_serial_jtag_driver_install(&cfg);
}

void cli_run(void)
{
    line_t line = {0};
    output("Automatic RF Key | help\r\n> ");
    for (;;) {
        unsigned char byte;
        if (usb_serial_jtag_read_bytes(&byte, 1, portMAX_DELAY) != 1) continue;
        int ready = line_feed(&line, byte);
        if (!ready) continue;
        const char *argv[ARG_COUNT];
        int argc = ready < 0 ? -1 : line_split(line.text, argv);
        esp_err_t err = ESP_ERR_INVALID_ARG;
        if (argc > 0) {
            xSemaphoreTake(lock, portMAX_DELAY);
            err = execute(argc, argv);
            xSemaphoreGive(lock);
        }
        if (err == ESP_OK) output("OK\r\n");
        else print_line("ERR %s | help", esp_err_to_name(err));
        output("> ");
    }
}
