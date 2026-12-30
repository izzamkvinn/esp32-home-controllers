#include "dht22.h"

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "esp_timer.h"

#define DHT22_START_LOW_US     1200
#define DHT22_BIT_ONE_MIN_US   40
/* datasheet: don't poll faster than once every 2 s */
#define DHT22_MIN_INTERVAL_US  (2000LL * 1000LL)

static const char *TAG = "dht22";

static gpio_num_t s_pin = GPIO_NUM_NC;
static portMUX_TYPE s_mux = portMUX_INITIALIZER_UNLOCKED;

static int64_t s_last_read_us = 0;
static bool s_have_last = false;
static dht22_reading_t s_last = {0};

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

/*
 * Reads the sensor response + 40 data bits. Runs with interrupts masked:
 * before this, a wifi/tick interrupt landing mid-bit would stretch the high
 * pulse and flip a 0 into a 1, which is where most of the bad checksums
 * were coming from.
 */
static esp_err_t read_frame(uint8_t data[5])
{
    esp_err_t err = ESP_OK;

    taskENTER_CRITICAL(&s_mux);

    /* sensor pulls low ~80 us, then high ~80 us before clocking 40 bits */
    if (wait_while_level(1, 60) < 0 ||
        wait_while_level(0, 100) < 0 ||
        wait_while_level(1, 100) < 0) {
        err = ESP_ERR_TIMEOUT;
    }

    for (int i = 0; i < 40 && err == ESP_OK; i++) {
        /* ~50 us low prefix before every bit */
        if (wait_while_level(0, 80) < 0) {
            err = ESP_ERR_TIMEOUT;
            break;
        }

        /* high pulse width encodes bit: ~26-28 us = 0, ~70 us = 1 */
        int high_us = wait_while_level(1, 100);
        if (high_us < 0) {
            err = ESP_ERR_TIMEOUT;
            break;
        }

        data[i / 8] <<= 1;
        if (high_us > DHT22_BIT_ONE_MIN_US) {
            data[i / 8] |= 1;
        }
    }

    taskEXIT_CRITICAL(&s_mux);
    return err;
}

esp_err_t dht22_init(gpio_num_t pin)
{
    s_pin = pin;
    s_have_last = false;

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

    /* polled too soon, hand back the last good reading instead of
     * hammering the sensor (it just returns stale data / times out) */
    int64_t now = esp_timer_get_time();
    if (s_have_last && (now - s_last_read_us) < DHT22_MIN_INTERVAL_US) {
        *out = s_last;
        return ESP_OK;
    }

    uint8_t data[5];
    memset(data, 0, sizeof(data));

    /* host start signal: pull low >= 1 ms, then let pull-up bring line high */
    gpio_set_level(s_pin, 0);
    esp_rom_delay_us(DHT22_START_LOW_US);
    gpio_set_level(s_pin, 1);

    esp_err_t err = read_frame(data);
    s_last_read_us = esp_timer_get_time();
    if (err != ESP_OK) {
        return err;
    }

    /* checksum is only the low 8 bits of the sum, comparing the full int
     * rejected every frame where the bytes added up past 255 */
    uint8_t sum = (uint8_t)(data[0] + data[1] + data[2] + data[3]);
    if (sum != data[4]) {
        ESP_LOGW(TAG, "checksum mismatch: calc=0x%02x recv=0x%02x", sum, data[4]);
        return ESP_ERR_INVALID_CRC;
    }

    uint16_t raw_rh = (uint16_t)((data[0] << 8) | data[1]);

    /* temperature is sign-magnitude (bit 15 = negative), not two's complement */
    uint16_t raw_t = (uint16_t)((data[2] << 8) | data[3]);
    float temp = (raw_t & 0x7FFF) / 10.0f;
    if (raw_t & 0x8000) {
        temp = -temp;
    }

    float rh = raw_rh / 10.0f;
    if (rh > 100.0f || temp < -40.0f || temp > 80.0f) {
        ESP_LOGW(TAG, "reading out of range: t=%.1f rh=%.1f", temp, rh);
        return ESP_ERR_INVALID_RESPONSE;
    }

    out->humidity_pct = rh;
    out->temperature_c = temp;
    s_last = *out;
    s_have_last = true;
    return ESP_OK;
}
