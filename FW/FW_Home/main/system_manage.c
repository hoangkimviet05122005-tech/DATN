#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_log.h>
#include "system_manage.h"
#include "connect_wifi.h"
#include "http_home.h"

static const char *TAG = "System";

void task_system_manage(void *pvParameters)
{
    const HomeKey_t *key = pvParameters;
    bool server_started = false;
    while (1)
    {
        if (!wifi_got_ip())
        {
            esp_err_t err = esp_wifi_connect();
            if (err != ESP_OK) ESP_LOGW(TAG, "Kết nối WiFi %s", esp_err_to_name(err));
        }
        else if (!server_started)
        {
            esp_err_t err = start_webserver(key);
            server_started = err == ESP_OK;
            if (!server_started) ESP_LOGE(TAG, "HTTP %s", esp_err_to_name(err));
        }
        vTaskDelay(pdMS_TO_TICKS(wifi_got_ip() ? 1000 : 5000));
    }
}
