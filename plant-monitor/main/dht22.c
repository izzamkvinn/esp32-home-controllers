#include "dht22.h"

#include <stdint.h>
#include <string.h>

#include "esp_check.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"

#define DHT22_START_LOW_US    1200
#define DHT22_BIT_ONE_MIN_US  40

static const char *TAG = "dht22";

static gpio_num_t s_pin = GPIO_NUM_NC;

/* Return how many microseconds the line stayed at `level`, or -1 on timeout. */
static int wait_while_level(int level, int timeout_us)
{
    int64_t start = esp_timer_get_time();
    while (gpio_get_level(s_pin) == level) {
        int elapsed = (int)(esp_timer_get_time() - start);
        if (elapsed > timeout_us) {
            return -1;
        }
    }
    return (int)(esp_timer_get_time() - start);
}

esp_err_t dht22_init(gpio_num_t pin)
{
    s_pin = pin;

    /* release the open-drain bus high before enabling the driver */
    ESP_RETURN_ON_ERROR(gpio_set_level(s_pin, 1), TAG, "set level failed");

    gpio_config_t cfg = {
        .pin_bit_mask = 1ULL << pin,
        .mode = GPIO_MODE_INPUT_OUTPUT_OD,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&cfg), TAG, "gpio config failed");
    ESP_RETURN_ON_ERROR(gpio_set_level(s_pin, 1), TAG, "set level failed");

    ESP_LOGI(TAG, "DHT22 ready on GPIO%d", pin);
    return ESP_OK;
}

esp_err_t dht22_read(dht22_reading_t *out)
{
    if (s_pin == GPIO_NUM_NC || out == NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    uint8_t data[5];
    memset(data, 0, sizeof(data));

    /* host start signal: pull low >= 1 ms, then let pull-up bring line high */
    gpio_set_level(s_pin, 0);
    esp_rom_delay_us(DHT22_START_LOW_US);
    gpio_set_level(s_pin, 1);

    /* sensor pulls low ~80 us, then high ~80 us before clocking 40 bits */
    if (wait_while_level(1, 60) < 0) {
        return ESP_ERR_TIMEOUT;
    }
    if (wait_while_level(0, 100) < 0) {
        return ESP_ERR_TIMEOUT;
    }
    if (wait_while_level(1, 100) < 0) {
        return ESP_ERR_TIMEOUT;
    }

    for (int i = 0; i < 40; i++) {
        /* ~50 us low prefix before every bit */
        if (wait_while_level(0, 80) < 0) {
            return ESP_ERR_TIMEOUT;
        }

        /* high pulse width encodes bit: ~26-28 us = 0, ~70 us = 1 */
        int high_us = wait_while_level(1, 100);
        if (high_us < 0) {
            return ESP_ERR_TIMEOUT;
        }

        data[i / 8] <<= 1;
        if (high_us > DHT22_BIT_ONE_MIN_US) {
            data[i / 8] |= 1;
        }
    }

    int sum = data[0] + data[1] + data[2] + data[3];
    if (sum != data[4]) {
        ESP_LOGW(TAG, "checksum mismatch: calc=%d recv=%u", sum, data[4]);
        return ESP_ERR_INVALID_CRC;
    }

    uint16_t raw_rh = (uint16_t)((data[0] << 8) | data[1]);
    int16_t raw_temp = (int16_t)((data[2] << 8) | data[3]);

    out->humidity_pct = raw_rh / 10.0f;
    out->temperature_c = raw_temp / 10.0f;
    return ESP_OK;
}
