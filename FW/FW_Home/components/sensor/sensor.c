#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <freertos/semphr.h>
#include <esp_log.h>
#include <esp_timer.h>
#include "define_parameter.h"
#include "device_control.h"
#include "sensor_driver.h"
#include "sensor_data.h"

static const char *TAG = "Sensor";
static SensorData_t sensor_data;
static SemaphoreHandle_t sensor_mutex;

void sensor_init(void)
{
    sensor_mutex = xSemaphoreCreateMutex();
    ESP_ERROR_CHECK(sensor_mutex ? ESP_OK : ESP_ERR_NO_MEM);
    dht11_init();
    mq6_init();
}

SensorData_t get_sensor_data(void)
{
    xSemaphoreTake(sensor_mutex, portMAX_DELAY);
    SensorData_t data = sensor_data;
    xSemaphoreGive(sensor_mutex);
    return data;
}

void read_sensor_task(void *pvParameters)
{
    bool alarm = false;
    while (1)
    {
        vTaskDelay(pdMS_TO_TICKS(SENSOR_PERIOD_MS));
        SensorData_t data = {0};
        data.dht_valid = dht11_read_data(&data);
        if (!data.dht_valid) ESP_LOGW(TAG, "Không đọc được DHT11");
        mq6_read_data(&data);
        data.sample_time_ms = esp_timer_get_time() / 1000;
        data.gas_ready = data.voltage_valid && data.sample_time_ms >= GAS_WAIT_SEC * 1000LL;
        // Nếu mất mẫu, giữ nguyên còi và báo trạng thái đo không hợp lệ.
        if (data.gas_ready)
            alarm = check_gas_alarm(data.gas_mv, GAS_THRESHOLD_MV, GAS_HYSTERESIS_MV, alarm);
        data.gas_alarm = alarm;
        set_gas_alarm(alarm);
        xSemaphoreTake(sensor_mutex, portMAX_DELAY);
        sensor_data = data;
        xSemaphoreGive(sensor_mutex);
        ESP_LOGD(TAG, "DHT11 %.1f C, %.1f %%, ADC %d", data.temperature, data.humidity, data.gas_raw);
    }
}
