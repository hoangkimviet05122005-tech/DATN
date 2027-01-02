#pragma once
#include <stdbool.h>
#include <stddef.h>

typedef enum {
    DEVICE_FAN,
    DEVICE_DOOR,
    DEVICE_LED,
    DEVICE_BUZZER,
} Device_t;

const char *read_command(Device_t device, const char *body, size_t len);
bool valid_key(const char *key);
