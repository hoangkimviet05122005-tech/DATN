#pragma once
#include "sdkconfig.h"

// Home_Sch.SchDoc - U1 ESP32-C3 SuperMini
#define GAS_ADC_GPIO       0
#define DHT_IO             3
#define DOOR_PWM           4
#define FAN_EN             5
#define LED_GPIO           6
#define BUZZ_EN            10

#define SERVO_FREQ         50
#define DOOR_OPEN_US       CONFIG_HOME_OPEN_US
#define DOOR_CLOSE_US      CONFIG_HOME_CLOSE_US
#define SERVO_TIME_MS      CONFIG_HOME_SERVO_MS

#define GAS_R3_KOHM        33
#define GAS_R4_KOHM        22
#define GAS_THRESHOLD_MV   CONFIG_HOME_GAS_ALARM_MV
#define GAS_WAIT_SEC       CONFIG_HOME_GAS_WAIT_SEC
#define GAS_HYSTERESIS_MV  100
#define GAS_SAMPLE_COUNT   32
#define SENSOR_PERIOD_MS   3000
#define API_KEY_SIZE       65
