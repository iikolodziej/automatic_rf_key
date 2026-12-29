#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "line.h"
#include "modem.h"
#include "rf_analyzer.h"
#include "storage.h"
#include "nvs.h"
#include "nvs_flash.h"

#define EDIT(set, slot, create, ...) \
    profiles_edit(set, slot, create, sizeof((const char *[]){__VA_ARGS__}) / sizeof(char *), \
                  (const char *[]){__VA_ARGS__})

static void numbers(void)
{
    uint32_t v = 12;
    assert(!parse_uint("", 10, &v));
    assert(!parse_uint("-1", UINT32_MAX, &v));
    assert(!parse_uint("0x10", UINT32_MAX, &v));
    assert(!parse_uint(" 4", 5, &v));
    assert(!parse_uint("5", 4, &v));
    assert(!parse_uint("4294967296", UINT32_MAX, &v));
    assert(v == 12);
    assert(parse_uint("4294967295", UINT32_MAX, &v) && v == UINT32_MAX);
    assert(parse_uint("000", 0, &v) && v == 0);
}

static void profiles_test(void)
{
    profiles_t set;
    profiles_defaults(&set);
    assert(profiles_valid(&set));
    profiles_t original = set;
    for (unsigned i = 0; i < PROFILE_COUNT; ++i)
        assert(profiles_button(&set, i + 1) == &set.slots[i]);
    assert(!profiles_button(&set, 0));
    assert(!EDIT(&set, 0, false, "name=changed", "button=2"));
    assert(!EDIT(&set, 0, true, "name=test"));
    assert(!EDIT(&set, 4, false, "name=test"));
    assert(!EDIT(&set, 0, false, "hz=433149999"));
    assert(!EDIT(&set, 0, false, "hz=434690001"));
    assert(!EDIT(&set, 0, false, "id=1048576"));
    assert(!EDIT(&set, 0, false, "us=65537"));
    assert(!EDIT(&set, 0, false, "button=256"));
    assert(!EDIT(&set, 0, false, "repeat=0"));
    assert(!EDIT(&set, 0, false, "cmd=16"));
    assert(!EDIT(&set, 0, false, "name=12345678901234567890"));
    assert(!EDIT(&set, 0, false, "name=two words"));
    assert(!EDIT(&set, 0, false, "name="));
    assert(!EDIT(&set, 0, false, "cmd=1", "cmd=2"));
    assert(!EDIT(&set, 0, false, "other=4"));
    assert(!EDIT(&set, 0, false, "proto=ev1527"));
    assert(!EDIT(&set, 0, false, "id=1", "proto=ev1527", "mod=fsk"));
    assert(!EDIT(&set, 0, false, "proto=ev1527", "id=0"));
    assert(!memcmp(&set, &original, sizeof set));
    assert(profiles_delete(&set, 2));
    assert(!profiles_delete(&set, 2));
    assert(!profiles_button(&set, 3));
    assert(!EDIT(&set, 2, false, "name=foo"));
    assert(EDIT(&set, 2, true, "button=3", "cmd=5", "name=lab_3", "proto=lab",
                "hz=434690000", "mod=ask", "id=1048575", "repeat=6", "us=800"));
    assert(!strcmp(profiles_button(&set, 3)->name, "lab_3"));
    assert(EDIT(&set, 0, false, "button=0"));
    assert(EDIT(&set, 1, false, "button=1"));
    assert(profiles_button(&set, 1) == &set.slots[1]);
    set.slots[0].active = 2;
    assert(!profiles_valid(&set));
    set = original;
    memset(set.slots[0].name, 'X', sizeof set.slots[0].name);
    assert(!profiles_valid(&set));
}

static void frames(void)
{
    profiles_t set;
    profiles_defaults(&set);
    rf_frame_t f;
    assert(rf_encode(&set.slots[0], &f) && f.count == 34);
    assert(f.pairs[0].high_us == 1750 && f.pairs[0].low_us == 350);
    assert(f.pairs[1].high_us == 1050 && f.pairs[2].high_us == 350);
    assert(f.pairs[33].low_us == 3500);
    assert(EDIT(&set, 0, false, "proto=ev1527", "id=524289", "cmd=9", "us=800"));
    assert(rf_encode(&set.slots[0], &f) && f.count == 25);
    assert(f.pairs[0].high_us == 800 && f.pairs[0].low_us == 24800);
    for (unsigned i = 1; i < f.count; ++i) {
        bool one = i == 1 || i == 20 || i == 21 || i == 24;
        assert(f.pairs[i].high_us == (one ? 2400 : 800));
        assert(f.pairs[i].low_us == (one ? 800 : 2400));
    }
    assert(EDIT(&set, 0, false, "proto=rolling"));
    assert(!rf_encode(&set.slots[0], &f) && !f.count);
    assert(!rf_encode(NULL, &f));
}

static void modem(void)
{
    profiles_t set;
    profiles_defaults(&set);
    rf_profile_t p = set.slots[0];
    modem_t m;
    assert(modem_build(&p, &m));
    assert(m.freq[0] == 0x10 && m.freq[1] == 0xb0 && m.freq[2] == 0x71);
    assert(m.format == 0x30 && m.pa[0] == 0 && m.pa[1] == 0x34 && m.frend0 == 0x11);
    p.mod = RF_ASK;
    assert(modem_build(&p, &m) && m.pa[0] != 0 && m.pa[0] != m.pa[1]);
    p.mod = RF_FSK;
    assert(modem_build(&p, &m) && m.format == 0 && m.frend0 == 0x10);
    for (p.hz = 433150000; p.hz <= 434690000; p.hz += 1000) {
        assert(modem_build(&p, &m));
        uint32_t word = (m.freq[0] << 16) | (m.freq[1] << 8) | m.freq[2];
        double delta = word * 26e6 / 65536.0 - p.hz;
        assert(delta >= -199 && delta <= 199);
    }
    assert(!modem_build(&p, &m));
    assert(modem_rssi_half_dbm(0) == -148);
    assert(modem_rssi_half_dbm(127) == -21);
    assert(modem_rssi_half_dbm(128) == -276);
    assert(modem_rssi_half_dbm(255) == -149);
}

static void analysis(void)
{
    profiles_t set;
    profiles_defaults(&set);
    rf_stats_t stats;
    analyzer_reference(&set.slots[0], &stats);
    assert(stats.references == 3 && stats.repeats == 2 && stats.bursts == 3);
    assert(stats.pulses == 204 && stats.min_us == 350 && stats.max_us == 3500);
    assert(stats.total_us == 3 * 145 * 350);
    analyzer_t a;
    analyzer_init(&a, &set.slots[0]);
    for (unsigned r = 0; r < 3; ++r) {
        analyzer_pulse(&a, false, 0);
        for (size_t i = 0; i + 1 < a.reference.count; ++i) {
            unsigned high = a.reference.pairs[i].high_us;
            if (r == 1) high += high / 10;
            if (r == 2 && i == 11) high *= 2;
            analyzer_pulse(&a, true, high);
            analyzer_pulse(&a, false, a.reference.pairs[i].low_us);
        }
        analyzer_gap(&a);
    }
    assert(a.stats.references == 2 && a.stats.repeats == 1);
    for (int i = 0; i < 500; ++i) {
        analyzer_pulse(&a, true, 10);
        analyzer_pulse(&a, false, 10);
    }
    analyzer_gap(&a);
    assert(a.stats.truncated == 1 && a.stats.bursts == 3);
}

static void lines(void)
{
    line_t line = {0};
    const char *args[ARG_COUNT];
    const char *input = "\t set  2\tcmd=2\b4 ";
    while (*input) assert(line_feed(&line, *input++) == 0);
    assert(line_feed(&line, '\r') == 1);
    assert(line_split(line.text, args) == 3 && !strcmp(args[2], "cmd=4"));
    assert(line_feed(&line, '\n') == 0);
    for (unsigned i = 0; i < LINE_LENGTH; ++i) line_feed(&line, ' ');
    line_feed(&line, '\b');
    assert(line_feed(&line, '\n') == -1);
    line_feed(&line, 0);
    assert(line_feed(&line, '\n') == -1);
    char many[] = "1 2 3 4 5 6 7 8 9 10 11 12 13";
    assert(line_split(many, args) == -1);
}

// Fake flash exercises the actual storage adapter, not flash wear or power loss.
static profiles_t persisted, staged;
static size_t stored_size;
static esp_err_t init_error, commit_error;
static unsigned handles;

esp_err_t nvs_flash_init(void) { return init_error; }
esp_err_t nvs_open(const char *ns, int mode, nvs_handle_t *h)
{
    assert(!strcmp(ns, "rf_key") && mode == NVS_READWRITE);
    *h = ++handles;
    return ESP_OK;
}
void nvs_close(nvs_handle_t h) { assert(h == 1); --handles; }
esp_err_t nvs_get_blob(nvs_handle_t h, const char *key, void *data, size_t *len)
{
    assert(h == 1 && !strcmp(key, "profiles") && *len >= stored_size);
    if (!stored_size) return ESP_ERR_NVS_NOT_FOUND;
    *len = stored_size;
    memcpy(data, &persisted, stored_size);
    return ESP_OK;
}
esp_err_t nvs_set_blob(nvs_handle_t h, const char *key, const void *data, size_t len)
{
    assert(h == 1 && !strcmp(key, "profiles") && len == sizeof staged);
    memcpy(&staged, data, len);
    return ESP_OK;
}
esp_err_t nvs_commit(nvs_handle_t h)
{
    assert(h == 1);
    if (commit_error) return commit_error;
    persisted = staged;
    stored_size = sizeof persisted;
    return ESP_OK;
}

static void storage(void)
{
    profiles_t set = {0}, loaded;
    assert(storage_load(&set) == ESP_OK && profiles_valid(&set));
    assert(EDIT(&set, 2, false, "name=roundtrip", "mod=fsk"));
    assert(storage_save(&set) == ESP_OK);
    assert(storage_load(&loaded) == ESP_OK && !memcmp(&set, &loaded, sizeof set));
    commit_error = ESP_FAIL;
    assert(storage_save(&set) == ESP_FAIL);
    --stored_size;
    assert(storage_load(&loaded) == ESP_ERR_INVALID_RESPONSE);
    ++stored_size;
    persisted.version++;
    assert(storage_load(&loaded) == ESP_ERR_INVALID_RESPONSE);
    assert(!memcmp(&set, &loaded, sizeof set));
    init_error = ESP_FAIL;
    assert(storage_load(&loaded) == ESP_FAIL);
    assert(!handles);
}

void spi_test(void);

int main(void)
{
    numbers();
    profiles_test();
    frames();
    modem();
    analysis();
    lines();
    storage();
    spi_test();
    puts("PASS: numbers, profiles, frames, modem, analysis, CLI lines, NVS and SPI (fakes)");
    return 0;
}
