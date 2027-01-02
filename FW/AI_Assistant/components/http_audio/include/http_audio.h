#pragma once
#include "esp_err.h"
#include "wav.h"

void http_audio_init(const char *server);
bool check_server(void);
esp_err_t send_audio_to_server(uint8_t *wav, size_t size, uint8_t *answer, WavData_t *audio);

