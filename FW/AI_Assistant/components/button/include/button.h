#pragma once
#include <stdbool.h>
#include <stdint.h>
void button_init(void);
void button_task(void *pvParameters);
bool wait_talk_button(uint32_t timeout_ms);
int get_volume(void);
