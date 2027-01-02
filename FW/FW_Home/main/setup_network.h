#pragma once
#include <esp_wifi.h>
#include "http_home.h"

void load_network_config(wifi_config_t *wifi, HomeKey_t *key);
void setup_network_task(void *pvParameters);
