#pragma once
#include <stdint.h>
#include <stddef.h>
#include <esp_err.h>

void i2s_speaker_init(void);
esp_err_t play_pcm16(const int16_t *samples, size_t count, int sample_rate);
