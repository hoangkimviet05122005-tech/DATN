#include <string.h>
#include "wav.h"

// ESP32-S3 dùng little endian giống RIFF PCM
static uint32_t read_u32(const uint8_t *data)
{
    uint32_t value;
    memcpy(&value, data, sizeof(value));
    return value;
}

void create_wav_header(uint8_t *wav, uint32_t count, int sample_rate)
{
    uint32_t size = count * 2;
    uint32_t file_size = size + 36;
    uint32_t byte_rate = sample_rate * 2;
    memcpy(wav, "RIFF", 4);
    memcpy(wav + 4, &file_size, 4);
    memcpy(wav + 8, "WAVEfmt ", 8);
    uint32_t format_size = 16;
    uint16_t format[] = {1, 1};
    uint16_t frame[] = {2, 16};
    memcpy(wav + 16, &format_size, 4);
    memcpy(wav + 20, format, 4);
    memcpy(wav + 24, &sample_rate, 4);
    memcpy(wav + 28, &byte_rate, 4);
    memcpy(wav + 32, frame, 4);
    memcpy(wav + 36, "data", 4);
    memcpy(wav + 40, &size, 4);
}

bool read_wav_data(const uint8_t *wav, size_t size, WavData_t *audio)
{
    if (!wav || !audio || size < WAV_HEADER_SIZE || memcmp(wav, "RIFF", 4) ||
        memcmp(wav + 8, "WAVE", 4) || read_u32(wav + 4) != size - 8) return false;

    // Bỏ qua LIST, JUNK và các chunk phụ do phần mềm TTS thêm vào
    int rate = 0;
    size_t pos = 12;
    while (size - pos >= 8)
    {
        const uint8_t *id = wav + pos;
        size_t len = read_u32(id + 4);
        pos += 8;
        if (len > size - pos || (len & 1) > size - pos - len) return false;

        if (!memcmp(id, "fmt ", 4))
        {
            if (len < 16 || read_u32(wav + pos) != 0x00010001 ||
                read_u32(wav + pos + 12) != 0x00100002) return false;
            rate = read_u32(wav + pos + 4);
            if (rate < 8000 || rate > 48000 || read_u32(wav + pos + 8) != rate * 2U)
                return false;
        }
        else if (!memcmp(id, "data", 4))
        {
            if (!rate || !len || (len & 1)) return false;
            audio->sample_rate = rate;
            audio->samples = (const int16_t *)(wav + pos);
            audio->count = len / 2;
            return true;
        }
        pos += len + (len & 1);
    }
    return false;
}
