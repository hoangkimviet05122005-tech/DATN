#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/queue.h>
#include <driver/gpio.h>
#include <driver/rmt_rx.h>
#include "define_parameter.h"
#include "sensor_driver.h"
#include "sensor_data.h"

static rmt_channel_handle_t rx_handle;
static QueueHandle_t received_queue;
static rmt_symbol_word_t symbols[64];

static bool receive_done(rmt_channel_handle_t channel, const rmt_rx_done_event_data_t *event, void *arg)
{
    BaseType_t wake = pdFALSE;
    xQueueOverwriteFromISR(received_queue, &event->num_symbols, &wake);
    return wake == pdTRUE;
}

void dht11_init(void)
{
    received_queue = xQueueCreate(1, sizeof(size_t));
    ESP_ERROR_CHECK(received_queue ? ESP_OK : ESP_ERR_NO_MEM);
    gpio_config_t io = {
        .pin_bit_mask = 1ULL << DHT_IO,
        .mode = GPIO_MODE_INPUT_OUTPUT_OD,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    ESP_ERROR_CHECK(gpio_set_level(DHT_IO, 1));
    ESP_ERROR_CHECK(gpio_config(&io));
    rmt_rx_channel_config_t config = {
        .gpio_num = DHT_IO,
        .resolution_hz = 1000000,
        .mem_block_symbols = 96,
        .clk_src = RMT_CLK_SRC_DEFAULT,
    };
    ESP_ERROR_CHECK(rmt_new_rx_channel(&config, &rx_handle));
    rmt_rx_event_callbacks_t callbacks = {.on_recv_done = receive_done};
    ESP_ERROR_CHECK(rmt_rx_register_event_callbacks(rx_handle, &callbacks, NULL));
    ESP_ERROR_CHECK(rmt_enable(rx_handle));
}

bool dht11_read_data(SensorData_t *data)
{
    rmt_receive_config_t config = {
        .signal_range_min_ns = 1000,
        .signal_range_max_ns = 1000000,
    };
    xQueueReset(received_queue);
    gpio_set_level(DHT_IO, 0);
    vTaskDelay(pdMS_TO_TICKS(30));
    esp_err_t err = rmt_receive(rx_handle, symbols, sizeof(symbols), &config);
    gpio_set_level(DHT_IO, 1);
    size_t count = 0;
    if (err != ESP_OK || xQueueReceive(received_queue, &count, pdMS_TO_TICKS(80)) != pdTRUE)
    {
        ESP_ERROR_CHECK(rmt_disable(rx_handle));
        ESP_ERROR_CHECK(rmt_enable(rx_handle));
        return false;
    }

    // Bỏ phần bắt đầu do ESP tạo ra. Tìm cặp xung phản hồi thấp/cao của DHT11.
    uint16_t high_us[40];
    size_t bits = 0;
    int low_us = 0;
    bool started = false;
    for (size_t i = 0; i < count * 2; i++)
    {
        rmt_symbol_word_t s = symbols[i / 2];
        int duration = i % 2 ? s.duration1 : s.duration0;
        int level = i % 2 ? s.level1 : s.level0;
        if (!duration) break;
        if (!level)
        {
            low_us = duration;
            continue;
        }
        if (!started)
        {
            if (low_us >= 62 && low_us <= 110 && duration >= 60 && duration <= 110)
                started = true;
            continue;
        }
        if (low_us < 30 || low_us > 75) return false;
        high_us[bits++] = duration;
        if (bits == 40) break;
    }
    return decode_dht11(high_us, bits, data);
}
