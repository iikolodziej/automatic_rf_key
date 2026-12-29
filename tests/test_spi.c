// Bus-level checks of the real CC1101 adapter. No emulation of the RF path.
#include "cc1101.h"
#include "profiles.h"
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_timer.h"
#include "esp_rom_sys.h"
#include "freertos/task.h"
#include <assert.h>
#include <string.h>

static int64_t now;
static int cs = 1;
static bool stuck, io_error, corrupt, no_transition;
static uint8_t regs[64], pa[2], state, version = 0x14;
static unsigned transactions;

int64_t esp_timer_get_time(void) { return now; }
void vTaskDelay(unsigned ticks) { now += ticks * 1000; }
void esp_rom_delay_us(unsigned us) { now += us; }
esp_err_t gpio_config(const gpio_config_t *cfg)
{
    assert(cfg->mode == GPIO_MODE_OUTPUT);
    return ESP_OK;
}
esp_err_t gpio_set_level(int pin, int value)
{
    if (pin == 21) cs = value;
    return ESP_OK;
}
int gpio_get_level(int pin)
{
    assert(pin == 20 && !cs);
    return stuck;
}
esp_err_t gpio_set_pull_mode(int pin, int mode)
{
    assert(pin == 20 && mode == GPIO_PULLUP_ONLY);
    return ESP_OK;
}
esp_err_t spi_bus_initialize(int host, const spi_bus_config_t *cfg, int dma)
{
    assert(host == SPI2_HOST && dma == SPI_DMA_DISABLED && cs == 1 && now >= 40);
    assert(cfg->mosi_io_num == 19 && cfg->miso_io_num == 20 && cfg->sclk_io_num == 18);
    return ESP_OK;
}
esp_err_t spi_bus_add_device(int host, const spi_device_interface_config_t *cfg, spi_device_handle_t *dev)
{
    assert(host == SPI2_HOST && cfg->mode == 0 && cfg->spics_io_num == -1);
    *dev = regs;
    return ESP_OK;
}
esp_err_t spi_device_transmit(spi_device_handle_t dev, spi_transaction_t *t)
{
    assert(dev == regs && !cs && t->length >= 8 && t->length <= 32);
    ++transactions;
    if (io_error) return ESP_FAIL;
    uint8_t op = t->tx_data[0];
    unsigned n = t->length / 8 - 1;
    if (!n) {
        switch (op) {
        case 0x30: memset(regs, 0, sizeof regs); state = 1; break;
        case 0x34: state = 13; break;
        case 0x35: if (!no_transition) state = 19; break;
        case 0x36: state = 1; break;
        case 0x39: assert(state == 1); state = 0; pa[1] = 0; break;
        default: assert(0);
        }
    } else if (op == 0xf0) t->rx_data[1] = 0;
    else if (op == 0xf1) t->rx_data[1] = version;
    else if (op == 0xf5) t->rx_data[1] = state;
    else if (op == 0xf4) t->rx_data[1] = 0xdb;
    else {
        unsigned addr = op & 0x3f;
        assert((addr < 0x30 && addr + n <= 0x30) || (addr == 0x3e && n == 2));
        if (n > 1) assert(op & 0x40);
        uint8_t *dest = addr == 0x3e ? pa : regs + addr;
        if (op & 0x80) {
            memcpy(t->rx_data + 1, dest, n);
            if (corrupt) t->rx_data[1] ^= 1;
        } else memcpy(dest, t->tx_data + 1, n);
    }
    return ESP_OK;
}

void spi_test(void)
{
    const cc_bus_t bus = {.sclk=18, .mosi=19, .miso=20, .cs=21};
    profiles_t set;
    profiles_defaults(&set);
    cc_info_t info;
    int rssi;
    assert(cc_init(&bus) == ESP_OK);
    assert(cc_probe(&info) == ESP_OK && info.version == 0x14 && regs[10] == 0);
    assert(cc_configure(&set.slots[0]) == ESP_OK);
    assert(regs[0] == 0x0d && regs[2] == 0x2e && regs[8] == 0x32);
    assert(regs[13] == 0x10 && regs[14] == 0xb0 && regs[15] == 0x71 && pa[1] == 0x34);
    assert(cc_start(false) == ESP_OK && state == 13);
    assert(cc_rssi(&rssi) == ESP_OK && rssi == -185);
    assert(cc_sleep() == ESP_OK && state == 0 && !pa[1]);
    assert(cc_configure(&set.slots[0]) == ESP_OK && pa[1] == 0x34);
    assert(cc_start(true) == ESP_OK && state == 19);
    assert(cc_idle() == ESP_OK && state == 1);
    no_transition = true;
    assert(cc_start(true) == ESP_ERR_TIMEOUT && cs);
    no_transition = false;
    corrupt = true;
    assert(cc_configure(&set.slots[0]) == ESP_ERR_INVALID_RESPONSE && cs);
    corrupt = false;
    version = 0xff;
    assert(cc_probe(&info) == ESP_ERR_INVALID_RESPONSE && cs);
    version = 0x14;
    io_error = true;
    assert(cc_probe(&info) == ESP_FAIL && cs);
    io_error = false;
    stuck = true;
    unsigned before = transactions;
    assert(cc_probe(&info) == ESP_ERR_TIMEOUT && transactions == before && cs);
    stuck = false;
    assert(cc_probe(&info) == ESP_OK && cs);
}
