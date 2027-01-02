#pragma once
#include <stdbool.h>
#include "esp_err.h"
#include "define_parameter.h"

typedef struct {
    char api_key[API_KEY_SIZE];
    char door_key[API_KEY_SIZE];
} HomeKey_t;

esp_err_t start_webserver(const HomeKey_t *key);
bool valid_key(const char *key);
