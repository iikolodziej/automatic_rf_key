#include "sdkconfig.h"
#include "cli.h"
#include "power_manager.h"
#include "radio.h"
#include "esp_log.h"

static const cc_bus_t bus = {
    .sclk = CONFIG_KEY_SCLK, .mosi = CONFIG_KEY_MOSI,
    .miso = CONFIG_KEY_MISO, .cs = CONFIG_KEY_CS,
};
#ifdef CONFIG_KEY_BUTTONS
static const int buttons[] = {CONFIG_KEY_BUTTON1, CONFIG_KEY_BUTTON2,
                              CONFIG_KEY_BUTTON3, CONFIG_KEY_BUTTON4};
#else
static const int *const buttons = NULL;
#endif

// Common pins of both C6 package variants, excluding USB, flash, UART0 and straps.
static bool valid_wiring(const int *keys)
{
    const int pins[] = {bus.sclk, bus.mosi, bus.miso, bus.cs,
                       CONFIG_KEY_GDO0, CONFIG_KEY_GDO2, CONFIG_KEY_LED};
    unsigned used = 0;
    for (unsigned i = 0; i < (keys ? 11U : 7U); ++i) {
        int n = i < 7 ? pins[i] : keys[i - 7];
        if (i == 6 && n == -1) continue;
        if (!(n >= 0 && (n <= 3 || n == 6 || n == 7 || (n >= 18 && n <= 23))))
            return false;
        if (i >= 7 && n > 7) return false;
        if (used & (1u << n)) return false;
        used |= 1u << n;
    }
    return true;
}

void app_main(void)
{
    if (!valid_wiring(buttons)) {
        ESP_LOGE("key", "Unsafe or duplicate GPIO. Check menuconfig / Automatic RF Key");
        return;
    }
#ifdef CONFIG_KEY_LED_LOW
    const bool active_low = true;
#else
    const bool active_low = false;
#endif
    // Keep diagnostics and profile editing available with a missing radio.
    esp_err_t err = radio_init(&bus, CONFIG_KEY_GDO0, CONFIG_KEY_GDO2);
    if (err != ESP_OK) ESP_LOGW("key", "CC1101: %s", esp_err_to_name(err));
    ESP_ERROR_CHECK(cli_init());
    ESP_ERROR_CHECK(power_init(CONFIG_KEY_LED, active_low, buttons, cli_button));
    cli_run();
}
