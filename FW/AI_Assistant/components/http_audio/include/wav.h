#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#define WAV_HEADER_SIZE 44

typedef struct {
    const int16_t *samples;
    size_t count;
    int sample_rate;
} WavData_t;

void create_wav_header(uint8_t *wav, uint32_t count, int sample_rate);
bool read_wav_data(const uint8_t *wav, size_t size, WavData_t *audio);
