#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_heap_caps.h>
#include <esp_wifi.h>
#include <esp_log.h>
#include <stdatomic.h>

#include "system_manage.h"
#include "connect_wifi.h"
#include "define_parameter.h"
#include "button.h"
#include "mic_inmp441.h"
#include "http_audio.h"
#include "speaker.h"
#include "face.h"

static const char *TAG = "System";
static atomic_bool server_ready = false;

void task_system_manage(void *pvParameters)
{
    while (1)
    {
        if (!wifi_got_ip())
        {
            atomic_store(&server_ready, false);
            ESP_LOGI(TAG, "Đang kết nối WiFi");
            esp_wifi_connect();
        }
        else
        {
            bool ready = check_server();
            atomic_store(&server_ready, ready);
            if (!ready) ESP_LOGW(TAG, "PC chưa phản hồi " HEALTH_URL);
        }
        vTaskDelay(pdMS_TO_TICKS(5000));
    }
}

static esp_err_t ask_question(uint8_t *wav, uint8_t *answer)
{
    size_t count = 0;
    robot_status("LISTEN");
    robot_listen_start();
    esp_err_t err = record_voice((int16_t *)(wav + WAV_HEADER_SIZE), &count);
    robot_listen_stop();
    if (err != ESP_OK) return err;
    if (count < SAMPLE_RATE / 5) return ESP_ERR_INVALID_SIZE;
    if (!wifi_got_ip()) return ESP_ERR_INVALID_STATE;

    create_wav_header(wav, count, SAMPLE_RATE);
    robot_status("THINK");
    WavData_t audio;
    err = send_audio_to_server(wav, WAV_HEADER_SIZE + count * 2, answer, &audio);
    if (err != ESP_OK) return err;

    robot_status("SPEAK");
    robot_talk_start();
    err = play_pcm16(audio.samples, audio.count, audio.sample_rate);
    robot_talk_stop();
    if (err == ESP_OK) robot_happy();
    return err;
}

void mic_task(void *pvParameters)
{
    // Dùng lại hai vùng nhớ PSRAM cho mọi lượt hỏi
    uint8_t *wav = heap_caps_malloc(WAV_HEADER_SIZE + MAX_SAMPLES * 2, MALLOC_CAP_SPIRAM);
    uint8_t *answer = heap_caps_malloc(MAX_ANSWER_SIZE, MALLOC_CAP_SPIRAM);
    if (!wav || !answer)
    {
        free(wav);
        free(answer);
        robot_status("RAM ERROR");
        ESP_LOGE(TAG, "Không đủ PSRAM");
        vTaskDelete(NULL);
        return;
    }
    while (1)
    {
        robot_status(!wifi_got_ip() ? "NO WIFI" : atomic_load(&server_ready) ? "READY" : "CHECK PC");
        if (!wait_talk_button(200) || !wifi_got_ip()) continue;

        // Vẫn cho hỏi nếu PC chỉ triển khai /api/audio
        esp_err_t err = ask_question(wav, answer);
        if (err != ESP_OK)
        {
            ESP_LOGE(TAG, "Lỗi hội thoại %s", esp_err_to_name(err));
            robot_status("ERROR");
            vTaskDelay(pdMS_TO_TICKS(1500));
        }
        // Không tự thu lại nếu nhấn TALK trong lúc chờ PC hoặc đang phát loa
        wait_talk_button(0);
    }
}

