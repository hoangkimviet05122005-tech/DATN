#pragma once
#include "sdkconfig.h"

// Bot_AI.SchDoc - U1 ESP32-S3-WROOM-1-N16R8
#define MIC_BCLK        4
#define MIC_WS          5
#define MIC_SD          6
#define AMP_BCLK        7
#define AMP_EN          14
#define AMP_LRCLK       15
#define AMP_DIN         16
#define I2C_SDA_PIN     CONFIG_SDA_GPIO
#define I2C_SCL_PIN     CONFIG_SCL_GPIO
#define BTN_VOL_DOWN    13
#define BTN_TALK        17
#define BTN_VOL_UP      18

#define SAMPLE_RATE     16000
#define MAX_RECORD_SEC  12
#define MAX_SAMPLES     (SAMPLE_RATE * MAX_RECORD_SEC)
#define MAX_ANSWER_SIZE (4 * 1024 * 1024)
#define AUDIO_URL       "/api/audio"
#define HEALTH_URL      "/api/health"

