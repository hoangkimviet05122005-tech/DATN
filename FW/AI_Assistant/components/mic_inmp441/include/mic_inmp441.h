#pragma once
#include <stdint.h>
#include <stddef.h>
#include <esp_err.h>

void i2s_mic_init(void);
esp_err_t record_voice(int16_t *samples, size_t *count);
