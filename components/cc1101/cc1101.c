#include "cc1101.h"
#include "modem.h"
#include <string.h>
#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "esp_check.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define TRY(expr) ESP_RETURN_ON_ERROR((expr), "cc1101", "%s", #expr)

enum {
    IOCFG2 = 0x00, IOCFG0 = 0x02, FIFOTHR = 0x03, PKTCTRL1 = 0x07, PKTCTRL0 = 0x08,
    CHANNR = 0x0a, FSCTRL1 = 0x0b, FSCTRL0 = 0x0c, FREQ2 = 0x0d,
    MDMCFG4 = 0x10, MDMCFG3 = 0x11, MDMCFG2 = 0x12, DEVIATN = 0x15,
    MCSM1 = 0x17, MCSM0 = 0x18, FOCCFG = 0x19, AGCCTRL2 = 0x1b,
    AGCCTRL1 = 0x1c, AGCCTRL0 = 0x1d, FREND1 = 0x21, FREND0 = 0x22,
    TEST2 = 0x2c, TEST1 = 0x2d, PATABLE = 0x3e,
    SRES = 0x30, SRX = 0x34, STX = 0x35, SIDLE = 0x36, SPWD = 0x39,
    PARTNUM = 0x30, VERSION_REG = 0x31, RSSI_REG = 0x34, MARCSTATE = 0x35,
    READ = 0x80, BURST = 0x40, IDLE_STATE = 1, RX_STATE = 13, TX_STATE = 19
};

static spi_device_handle_t dev;
static cc_bus_t bus;

static esp_err_t wait_ready(void)
{
    int64_t until = esp_timer_get_time() + 10000;
    while (gpio_get_level(bus.miso)) {
        if (esp_timer_get_time() >= until) return ESP_ERR_TIMEOUT;
        vTaskDelay(1);
    }
    return ESP_OK;
}

// CS is held manually through CHIP_RDYn and the entire transfer (TI §10, §19).
static esp_err_t transfer(uint8_t addr, const uint8_t *out, uint8_t *in, size_t n)
{
    if (!dev) return ESP_ERR_INVALID_STATE;
    if (n > 3) return ESP_ERR_INVALID_SIZE;
    spi_transaction_t t = {.length = (n + 1) * 8,
        .flags = SPI_TRANS_USE_TXDATA | SPI_TRANS_USE_RXDATA};
    t.tx_data[0] = addr;
    if (out) memcpy(t.tx_data + 1, out, n);
    TRY(gpio_set_level(bus.cs, 0));
    esp_err_t err = wait_ready();
    if (err == ESP_OK) err = spi_device_transmit(dev, &t);
    if (err == ESP_OK && addr == SRES) {
        esp_rom_delay_us(2);
        err = wait_ready();
    }
    esp_err_t release = gpio_set_level(bus.cs, 1);
    if (err != ESP_OK) return err;
    if (release != ESP_OK) return release;
    if (t.rx_data[0] & 0x80) return ESP_ERR_INVALID_RESPONSE;
    if (in) memcpy(in, t.rx_data + 1, n);
    return ESP_OK;
}

static esp_err_t strobe(uint8_t code)
{
    return transfer(code, NULL, NULL, 0);
}

static esp_err_t status(uint8_t reg, uint8_t *value)
{
    return transfer(READ | BURST | reg, NULL, value, 1);
}

static esp_err_t write_checked(uint8_t reg, const uint8_t *data, size_t n)
{
    uint8_t addr = reg | (n > 1 ? BURST : 0);
    uint8_t check[3];
    TRY(transfer(addr, data, NULL, n));
    TRY(transfer(addr | READ, NULL, check, n));
    return memcmp(data, check, n) ? ESP_ERR_INVALID_RESPONSE : ESP_OK;
}

static esp_err_t wait_state(uint8_t expected)
{
    int64_t until = esp_timer_get_time() + 20000;
    do {
        uint8_t first, second;
        TRY(status(MARCSTATE, &first));
        TRY(status(MARCSTATE, &second));
        if (first == second && (first & 31) == expected) return ESP_OK;
        vTaskDelay(1);
    } while (esp_timer_get_time() < until);
    return ESP_ERR_TIMEOUT;
}

esp_err_t cc_idle(void)
{
    TRY(strobe(SIDLE));
    return wait_state(IDLE_STATE);
}

esp_err_t cc_init(const cc_bus_t *pins)
{
    if (dev || !pins) return ESP_ERR_INVALID_STATE;
    bus = *pins;
    // Manual power-up sequence before SPI takes ownership of CLK and SI.
    TRY(gpio_set_level(bus.cs, 1));
    TRY(gpio_set_level(bus.sclk, 1));
    TRY(gpio_set_level(bus.mosi, 0));
    gpio_config_t outputs = {.mode = GPIO_MODE_OUTPUT,
        .pin_bit_mask = (1ULL << bus.cs) | (1ULL << bus.sclk) | (1ULL << bus.mosi)};
    TRY(gpio_config(&outputs));
    TRY(gpio_set_level(bus.cs, 0));
    esp_rom_delay_us(2);
    TRY(gpio_set_level(bus.cs, 1));
    esp_rom_delay_us(45);

    spi_bus_config_t config = {.mosi_io_num = bus.mosi, .miso_io_num = bus.miso,
        .sclk_io_num = bus.sclk, .quadwp_io_num = -1, .quadhd_io_num = -1};
    spi_device_interface_config_t chip = {.clock_speed_hz = 2000000,
        .mode = 0, .spics_io_num = -1, .queue_size = 1};
    TRY(spi_bus_initialize(SPI2_HOST, &config, SPI_DMA_DISABLED));
    TRY(spi_bus_add_device(SPI2_HOST, &chip, &dev));
    TRY(gpio_set_pull_mode(bus.miso, GPIO_PULLUP_ONLY));
    return ESP_OK;
}

esp_err_t cc_probe(cc_info_t *info)
{
    if (!info) return ESP_ERR_INVALID_ARG;
    TRY(strobe(SRES));
    TRY(wait_state(IDLE_STATE));
    TRY(status(PARTNUM, &info->part));
    TRY(status(VERSION_REG, &info->version));
    if (info->part || !info->version || info->version == 0xff)
        return ESP_ERR_INVALID_RESPONSE;
    const uint8_t test = 0x55, zero = 0, hiz = 0x2e;
    TRY(write_checked(IOCFG0, &hiz, 1));
    TRY(write_checked(CHANNR, &test, 1));
    return write_checked(CHANNR, &zero, 1);
}

esp_err_t cc_configure(const rf_profile_t *p)
{
    modem_t m;
    if (!modem_build(p, &m)) return ESP_ERR_INVALID_ARG;
    TRY(cc_idle());
    const uint8_t regs[][2] = {
        {IOCFG0, 0x2e}, {IOCFG2, 0x0d}, // GDO0 TX input, GDO2 asynchronous RX
        {PKTCTRL1, 0}, {PKTCTRL0, 0x32}, // async, infinite length, no packet CRC
        {CHANNR, 0}, {FSCTRL1, 0x06}, {FSCTRL0, 0},
        {MDMCFG4, 0xc8}, {MDMCFG3, 0x83}, // 101.56 kHz BW, 9.596 kBaud
        {MDMCFG2, m.format}, {DEVIATN, m.deviation},
        {MCSM1, 0x00}, {MCSM0, 0x18}, // calibrate on IDLE -> RX/TX
        // TI DN022: initial ASK/OOK settings for the 100 kHz filter.
        {FOCCFG, m.foc}, {AGCCTRL2, p->mod == RF_FSK ? 0x03 : 0x04},
        {AGCCTRL1, p->mod == RF_FSK ? 0x40 : 0x00},
        {AGCCTRL0, p->mod == RF_FSK ? 0x91 : 0x92},
        {FREND1, 0x56}, {FREND0, m.frend0}, {FIFOTHR, 0x47},
        {TEST2, 0x81}, {TEST1, 0x35}
    };
    for (size_t i = 0; i < sizeof regs / sizeof regs[0]; ++i)
        TRY(write_checked(regs[i][0], &regs[i][1], 1));
    TRY(write_checked(FREQ2, m.freq, sizeof m.freq));
    // Only the first PA entry survives SPWD. Always reload the table.
    return write_checked(PATABLE, m.pa, sizeof m.pa);
}

esp_err_t cc_start(bool transmit)
{
    TRY(strobe(transmit ? STX : SRX));
    return wait_state(transmit ? TX_STATE : RX_STATE);
}

esp_err_t cc_rssi(int *half_dbm)
{
    if (!half_dbm) return ESP_ERR_INVALID_ARG;
    uint8_t raw;
    TRY(status(RSSI_REG, &raw));
    *half_dbm = modem_rssi_half_dbm(raw);
    return ESP_OK;
}

esp_err_t cc_sleep(void)
{
    TRY(cc_idle());
    return strobe(SPWD);
}
