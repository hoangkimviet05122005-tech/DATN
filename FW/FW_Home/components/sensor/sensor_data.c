#include "sensor_data.h"

bool decode_dht11(const uint16_t *high_us, size_t count, SensorData_t *data)
{
    // Sau xung phản hồi 80 us là 40 bit, bit 0 khoảng 26 us, bit 1 khoảng 70 us
    if (count != 40) return false;
    uint8_t value[5] = {0};
    for (int i = 0; i < 40; i++)
    {
        if (high_us[i] < 15 || high_us[i] > 95) return false;
        value[i / 8] = (value[i / 8] << 1) | (high_us[i] > 48);
    }
    uint8_t sum = value[0] + value[1] + value[2] + value[3];
    if (sum != value[4] || value[1] > 9 || value[3] > 9) return false;
    float temp = value[2] + value[3] * 0.1f;
    float humidity = value[0] + value[1] * 0.1f;
    if (humidity > 100 || temp > 50 || humidity == 0) return false;
    data->temperature = temp;
    data->humidity = humidity;
    return true;
}

bool check_gas_alarm(int gas_mv, int threshold, int hysteresis, bool last_alarm)
{
    if (threshold <= 0) return false;
    if (gas_mv >= threshold) return true;
    int clear_mv = threshold > hysteresis ? threshold - hysteresis : 0;
    return last_alarm && gas_mv > clear_mv;
}
