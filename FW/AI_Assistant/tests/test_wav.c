#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "wav.h"

int main(void)
{
    uint8_t wav[60] = {0};
    WavData_t audio;
    create_wav_header(wav, 2, 16000);
    wav[44] = 42;
    assert(read_wav_data(wav, 48, &audio));
    assert(audio.count == 2 && audio.sample_rate == 16000 && audio.samples[0] == 42);
    for (size_t n = 0; n < 48; n++) assert(!read_wav_data(wav, n, &audio));
    wav[22] = 2;
    assert(!read_wav_data(wav, 48, &audio));
    create_wav_header(wav, 2, 24000);
    memmove(wav + 46, wav + 36, 12);
    memcpy(wav + 36, "JUNK", 4);
    wav[40] = 1;
    wav[4] = 50;
    assert(read_wav_data(wav, 58, &audio));
    assert(audio.sample_rate == 24000 && audio.samples[0] == 42);
    memset(wav + 40, 255, 4);
    assert(!read_wav_data(wav, 58, &audio));
    puts("WAV OK");
}
