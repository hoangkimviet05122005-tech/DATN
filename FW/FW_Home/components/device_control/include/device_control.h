#pragma once
#include <stdbool.h>
#include <esp_err.h>

typedef enum {
    DOOR_UNKNOWN,
    DOOR_OPEN,
    DOOR_CLOSED,
} DoorState_t;

typedef struct {
    bool fan_on;
    bool led_on;
    bool buzzer_on;
    bool servo_running;
    DoorState_t door;
} DeviceData_t;

void device_init(void);
esp_err_t set_fan(bool on);
esp_err_t set_led(bool on);
esp_err_t set_door(bool open);
esp_err_t test_buzzer(void);
void set_gas_alarm(bool alarm);
DeviceData_t get_device_state(void);
