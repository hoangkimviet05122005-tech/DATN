#include <stdio.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <nvs_flash.h>

#include "system_manage.h"
#include "setup_network.h"
#include "device_control.h"
#include "connect_wifi.h"
#include "sensor.h"

void app_main(void)
{
    device_init();
    ESP_ERROR_CHECK(nvs_flash_init());
    sensor_init();
    ESP_ERROR_CHECK(xTaskCreate(read_sensor_task, "read_sensor_task", 4096, NULL, 5, NULL)
                    == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);

    static HomeKey_t home_key;
    wifi_config_t wifi = {0};
    setvbuf(stdin, NULL, _IONBF, 0);
    load_network_config(&wifi, &home_key);
    setup_wifi_init(&wifi);
    ESP_ERROR_CHECK(xTaskCreate(task_system_manage, "system_manage", 4096, &home_key, 4, NULL)
                    == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
    ESP_ERROR_CHECK(xTaskCreate(setup_network_task, "setup_network", 4096, NULL, 3, NULL)
                    == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}
