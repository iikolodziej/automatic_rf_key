#include "power_manager.h"
#include <stdatomic.h>
#include "driver/gpio.h"
#include "esp_sleep.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_check.h"

#define CHECK(expr) ESP_RETURN_ON_ERROR((expr), "power", "%s", #expr)

static int led = -1;
static bool inverted;
static const int *keys;
static uint64_t wake_mask;
static button_handler_t on_press;
static TaskHandle_t button_task;
static atomic_bool inhibit;

void power_led(bool on)
{
    if (led >= 0) gpio_set_level(led, on != inverted);
}

bool power_has_buttons(void)
{
    return wake_mask != 0;
}

static unsigned pressed(void)
{
    unsigned mask = 0;
    for (unsigned i = 0; i < 4; ++i)
        if (!gpio_get_level(keys[i])) mask |= 1U << i;
    return mask;
}

static void edge(void *arg)
{
    BaseType_t wake = pdFALSE;
    vTaskNotifyGiveFromISR(button_task, &wake);
    if (wake) portYIELD_FROM_ISR();
}

static void buttons_loop(void *arg)
{
    bool armed = false;
    for (;;) {
        // Wait for a stable release at boot, after wake, and after any chord.
        if (armed) ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        vTaskDelay(pdMS_TO_TICKS(30));
        unsigned mask = pressed();
        if (atomic_exchange(&inhibit, false)) armed = false;
        if (armed && mask && !(mask & (mask - 1)))
            on_press((unsigned)__builtin_ctz(mask) + 1);
        armed = mask == 0;
    }
}

esp_err_t power_init(int led_pin, bool active_low, const int *buttons, button_handler_t handler)
{
    led = led_pin;
    inverted = active_low;
    if (led >= 0) {
        power_led(false);
        gpio_config_t cfg = {.pin_bit_mask = 1ULL << led, .mode = GPIO_MODE_OUTPUT};
        CHECK(gpio_config(&cfg));
    }
    if (!buttons) return ESP_OK;
    keys = buttons;
    on_press = handler;
    for (int i = 0; i < 4; ++i) wake_mask |= 1ULL << keys[i];
    gpio_config_t cfg = {.pin_bit_mask = wake_mask, .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE, .intr_type = GPIO_INTR_NEGEDGE};
    CHECK(gpio_config(&cfg));
    CHECK(gpio_install_isr_service(0));
    if (xTaskCreate(buttons_loop, "buttons", 5120, NULL, 5, &button_task) != pdPASS)
        return ESP_ERR_NO_MEM;
    for (int i = 0; i < 4; ++i) CHECK(gpio_isr_handler_add(keys[i], edge, NULL));
    return ESP_OK;
}

esp_err_t power_sleep(bool deep)
{
    if (!wake_mask || pressed()) return ESP_ERR_INVALID_STATE;
    CHECK(esp_sleep_enable_ext1_wakeup_io(wake_mask, ESP_EXT1_WAKEUP_ANY_LOW));
    atomic_store(&inhibit, true);
    power_led(false);
    if (deep) esp_deep_sleep_start();
    esp_err_t err = esp_light_sleep_start();
    esp_err_t cleanup = esp_sleep_disable_ext1_wakeup_io(wake_mask);
    xTaskNotifyGive(button_task);
    return err == ESP_OK ? cleanup : err;
}
