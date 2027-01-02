#pragma once
#include <stddef.h>
#include "sensor.h"

bool decode_dht11(const uint16_t *high_us, size_t count, SensorData_t *data);
bool check_gas_alarm(int gas_mv, int threshold, int hysteresis, bool last_alarm);
