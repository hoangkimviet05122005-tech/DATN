#pragma once
#include <stdbool.h>
#include <esp_wifi.h>
void setup_wifi_init(wifi_config_t *wifi_config);
bool wifi_got_ip(void);


