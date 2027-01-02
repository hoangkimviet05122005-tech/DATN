#pragma once
#include "sensor.h"

void dht11_init(void);
bool dht11_read_data(SensorData_t *data);
void mq6_init(void);
void mq6_read_data(SensorData_t *data);
