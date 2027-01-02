#pragma once
#include <stdint.h>
#include <stdbool.h>

typedef struct {
    bool dht_valid;
    float temperature;
    float humidity;
    bool adc_valid;
    int gas_raw;
    bool voltage_valid;
    int adc_mv;
    int gas_mv;
    bool gas_ready;
    bool gas_alarm;
    int64_t sample_time_ms;
} SensorData_t;

void sensor_init(void);
void read_sensor_task(void *pvParameters);
SensorData_t get_sensor_data(void);
