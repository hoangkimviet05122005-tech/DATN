#include <string.h>
#include <stdio.h>
#include <esp_log.h>
#include <esp_http_client.h>

#include "http_audio.h"
#include "define_parameter.h"

static const char *TAG = "HttpAudio";

static char audio_url[144];
static char health_url[144];

void http_audio_init(const char *server)
{
    snprintf(audio_url, sizeof(audio_url), "%s%s", server, AUDIO_URL);
    snprintf(health_url, sizeof(health_url), "%s%s", server, HEALTH_URL);
    ESP_LOGI(TAG, "Server %s", server);
}

typedef struct {
    uint8_t *data;
    size_t size;
    bool full;
} AnswerBuffer_t;

static esp_err_t http_event_handler(esp_http_client_event_t *event)
{
    if (event->event_id != HTTP_EVENT_ON_DATA || event->data_len <= 0) return ESP_OK;
    AnswerBuffer_t *answer = event->user_data;
    if (answer->full || event->data_len > MAX_ANSWER_SIZE - answer->size)
    {
        answer->full = true;
        return ESP_ERR_INVALID_SIZE;
    }
    memcpy(answer->data + answer->size, event->data, event->data_len);
    answer->size += event->data_len;
    return ESP_OK;
}

bool check_server(void)
{
    esp_http_client_config_t config = {
        .url = health_url,
        .timeout_ms = 2500,
        .disable_auto_redirect = true,
    };
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) return false;
    bool ready = esp_http_client_perform(client) == ESP_OK &&
                 esp_http_client_get_status_code(client) == 200;
    esp_http_client_cleanup(client);
    return ready;
}

esp_err_t send_audio_to_server(uint8_t *wav, size_t size, uint8_t *answer, WavData_t *audio)
{
    AnswerBuffer_t buffer = {.data = answer};
    esp_http_client_config_t config = {
        .url = audio_url,
        .method = HTTP_METHOD_POST,
        .timeout_ms = 60000,
        .event_handler = http_event_handler,
        .user_data = &buffer,
        .buffer_size = 4096,
        .disable_auto_redirect = true,
    };
    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (!client) return ESP_ERR_NO_MEM;
    esp_err_t err = esp_http_client_set_post_field(client, (const char *)wav, size);
    if (err == ESP_OK) err = esp_http_client_set_header(client, "Content-Type", "audio/wav");
    if (err == ESP_OK) err = esp_http_client_set_header(client, "Accept", "audio/wav");
    if (err == ESP_OK) err = esp_http_client_perform(client);
    int status = esp_http_client_get_status_code(client);
    ESP_LOGI(TAG, "HTTP %d, gửi %u byte, nhận %u byte", status, (unsigned)size, (unsigned)buffer.size);
    esp_http_client_cleanup(client);

    if (buffer.full) return ESP_ERR_INVALID_SIZE;
    if (err != ESP_OK) return err;
    if (status != 200) return ESP_FAIL;
    if (!read_wav_data(answer, buffer.size, audio)) return ESP_ERR_INVALID_RESPONSE;
    return ESP_OK;
}




