#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <driver/gpio.h>
#include <esp_log.h>
#include <stdatomic.h>

#include "button.h"
#include "define_parameter.h"

static const char *TAG = "Button";
static QueueHandle_t talk_queue;
static atomic_int volume = 40;

void button_init(void)
{
    gpio_config_t config = {
        .pin_bit_mask = (1ULL << BTN_TALK) | (1ULL << BTN_VOL_UP) | (1ULL << BTN_VOL_DOWN),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&config));
    talk_queue = xQueueCreate(1, sizeof(bool));
    ESP_ERROR_CHECK(talk_queue ? ESP_OK : ESP_ERR_NO_MEM);
}

int get_volume(void)
{
    return atomic_load(&volume);
}

bool wait_talk_button(uint32_t timeout_ms)
{
    bool pressed;
    return xQueueReceive(talk_queue, &pressed, pdMS_TO_TICKS(timeout_ms)) == pdTRUE;
}

void button_task(void *pvParameters)
{
    const int button_gpio[] = {BTN_TALK, BTN_VOL_UP, BTN_VOL_DOWN};
    int count[3] = {0};
    bool pressed[3] = {false};
    while (1)
    {
        for (int i = 0; i < 3; i++)
        {
            // Nút nhấn mức thấp, chỉ nhận sau 3 lần đọc ổn định
            bool state = gpio_get_level(button_gpio[i]) == 0;
            if (state == pressed[i])
            {
                count[i] = 0;
                continue;
            }
            if (++count[i] < 3) continue;
            count[i] = 0;
            pressed[i] = state;
            if (!state) continue;

            if (button_gpio[i] == BTN_TALK)
            {
                xQueueOverwrite(talk_queue, &state);
            }
            else
            {
                int value = get_volume() + (button_gpio[i] == BTN_VOL_UP ? 10 : -10);
                if (value >= 0 && value <= 100) atomic_store(&volume, value);
                ESP_LOGI(TAG, "Âm lượng %d%%", get_volume());
            }
        }
        vTaskDelay(pdMS_TO_TICKS(10));
    }
}
