#include <driver/i2s_std.h>
#include <driver/gpio.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include "speaker.h"
#include "define_parameter.h"
#include "button.h"

static i2s_chan_handle_t tx_handle;

void i2s_speaker_init(void)
{
    ESP_ERROR_CHECK(gpio_set_direction(AMP_EN, GPIO_MODE_OUTPUT));
    ESP_ERROR_CHECK(gpio_set_level(AMP_EN, 0));
    i2s_chan_config_t channel = I2S_CHANNEL_DEFAULT_CONFIG(I2S_NUM_1, I2S_ROLE_MASTER);
    channel.dma_desc_num = 4;
    channel.dma_frame_num = 160;
    channel.auto_clear = true;
    ESP_ERROR_CHECK(i2s_new_channel(&channel, &tx_handle, NULL));
    i2s_std_config_t config = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(SAMPLE_RATE),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_STEREO),
        .gpio_cfg = {
            .bclk = AMP_BCLK, .ws = AMP_LRCLK, .dout = AMP_DIN,
            .mclk = I2S_GPIO_UNUSED, .din = I2S_GPIO_UNUSED,
        },
    };
    ESP_ERROR_CHECK(i2s_channel_init_std_mode(tx_handle, &config));
}

esp_err_t play_pcm16(const int16_t *samples, size_t count, int sample_rate)
{
    i2s_std_clk_config_t clock = I2S_STD_CLK_DEFAULT_CONFIG(sample_rate);
    esp_err_t err = i2s_channel_reconfig_std_clock(tx_handle, &clock);
    if (err != ESP_OK) return err;
    err = i2s_channel_enable(tx_handle);
    if (err != ESP_OK) return err;

    int16_t stereo[320];
    gpio_set_level(AMP_EN, 1);
    while (count)
    {
        size_t len = count > 160 ? 160 : count;
        int volume = get_volume();
        for (size_t i = 0; i < len; i++)
        {
            // Phát cùng tín hiệu cho cả hai kênh MAX98357A
            int16_t value = samples[i] * volume / 100;
            stereo[2 * i] = value;
            stereo[2 * i + 1] = value;
        }
        size_t written = 0;
        err = i2s_channel_write(tx_handle, stereo, len * 4, &written, 500);
        if (err != ESP_OK || written != len * 4)
        {
            if (err == ESP_OK) err = ESP_ERR_TIMEOUT;
            break;
        }
        samples += len;
        count -= len;
    }
    // Đợi 4 buffer DMA phát hết trước khi tắt ampli
    vTaskDelay(pdMS_TO_TICKS(640000 / sample_rate + 30));
    gpio_set_level(AMP_EN, 0);
    esp_err_t stop = i2s_channel_disable(tx_handle);
    return err == ESP_OK ? stop : err;
}
