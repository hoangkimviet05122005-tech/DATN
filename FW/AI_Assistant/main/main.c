#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <nvs_flash.h>
#include <esp_log.h>

#include "system_manage.h"
#include "setup_network.h"
#include "http_audio.h"
#include "connect_wifi.h"
#include "speaker.h"
#include "mic_inmp441.h"
#include "face.h"
#include "button.h"
#include "define_parameter.h"

void app_main(void)
{
    ESP_ERROR_CHECK(nvs_flash_init());
    button_init();
    i2s_speaker_init();
    i2s_mic_init();
    face_init();
    ESP_ERROR_CHECK(xTaskCreate(face_task, "face_task", 4096, NULL, 5, NULL) == pdPASS
                    ? ESP_OK : ESP_ERR_NO_MEM);

    wifi_config_t wifi = {
        .sta = {.ssid = CONFIG_BOT_WIFI_SSID, .password = CONFIG_BOT_WIFI_PASSWORD},
    };
    static char server[128];
    load_network_config(&wifi, server, sizeof(server));
    http_audio_init(server);
    setup_wifi_init(&wifi);
    ESP_ERROR_CHECK(xTaskCreate(task_system_manage, "system_manage", 6144, NULL, 4, NULL)
                    == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
    ESP_ERROR_CHECK(xTaskCreate(button_task, "button_task", 3072, NULL, 5, NULL)
                    == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
    ESP_ERROR_CHECK(xTaskCreate(mic_task, "mic_task", 10240, NULL, 5, NULL)
                    == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}


