#include <driver/i2s_std.h>
#include "mic_inmp441.h"
#include "define_parameter.h"
#include "button.h"

static i2s_chan_handle_t rx_handle;

void i2s_mic_init(void)
{
    i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_0, I2S_ROLE_MASTER);
    ESP_ERROR_CHECK(i2s_new_channel(&channel, NULL, &rx_handle));
    i2s_std_config_t config = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(SAMPLE_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_32BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = {
            .bclk = MIC_BCLK, .ws = MIC_WS, .din = MIC_SD,
            .mclk = I2S_GPIO_UNUSED, .dout = I2S_GPIO_UNUSED,
        },
    };
    config.slot_cfg.slot_mask = I2S_STD_SLOT_LEFT;
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(rx_handle, &config));
}

esp_err_t record_voice(int16_t *samples, size_t *count)
{
    int32_t raw[320];
    *count = 0;
    esp_err_t err = i2s_channel_enable(rx_handle);
    if (err != ESP_OK) return err;

    while (*count < MAX_SAMPLES)
    {
        size_t bytes_read = 0;
        err = i2s_channel_read(rx_handle, raw, sizeof(raw), &bytes_read, 500);
        if (err != ESP_OK || !bytes_read)
        {
            if (err == ESP_OK) err = ESP_ERR_TIMEOUT;
            break;
        }
        for (size_t i = 0; i < bytes_read / sizeof(int32_t) && *count < MAX_SAMPLES; i++)
        {
            // Tăng biên độ 4 lần, tránh tràn số khi nói sát mic
            int32_t value = raw[i] >> 14;
            if (value > INT16_MAX) value = INT16_MAX;
            if (value < INT16_MIN) value = INT16_MIN;
            samples[(*count)++] = (int16_t)value;
        }
        if (wait_talk_button(0)) break;
    }
    esp_err_t stop = i2s_channel_disable(rx_handle);
    return err == ESP_OK ? stop : err;
}
