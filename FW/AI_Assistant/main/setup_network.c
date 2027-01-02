#include <stdio.h>
#include <string.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <driver/gpio.h>
#include <nvs.h>
#include <lwip/inet.h>
#include <lwip/sockets.h>

#include "setup_network.h"
#include "define_parameter.h"
#include "face.h"

typedef struct {
    char ssid[33];
    char password[64];
    char ip[16];
} NetworkData_t;

static void read_line(const char *name, char *value, size_t size, bool hidden)
{
    size_t count = 0;
    printf("%s > ", name);
    fflush(stdout);
    while (1)
    {
        int c = getchar();
        if (c == EOF)
        {
            clearerr(stdin);
            vTaskDelay(pdMS_TO_TICKS(20));
            continue;
        }
        if (c == '\r' || c == '\n')
        {
            if (count == 0) continue;
            if (count < size)
            {
                value[count] = 0;
                printf("\n");
                return;
            }
            count = 0;
            printf("\nQuá dài, nhập lại %s > ", name);
        }
        else if (c == 8 || c == 127)
        {
            if (count)
            {
                count--;
                printf("\b \b");
            }
        }
        else if (c >= 32)
        {
            if (count < size - 1) value[count] = c;
            count++;
            putchar(hidden ? '*' : c);
        }
        fflush(stdout);
    }
}

void load_network_config(wifi_config_t *wifi, char *server, size_t size)
{
    NetworkData_t data = {0};
    nvs_handle_t handle;
    ESP_ERROR_CHECK(nvs_open("bot", NVS_READWRITE, &handle));
    size_t len = sizeof(data);
    bool saved = nvs_get_blob(handle, "network", &data, &len) == ESP_OK && len == sizeof(data);
    if (!gpio_get_level(BTN_TALK) || (!saved && !CONFIG_BOT_WIFI_SSID[0]))
    {
        robot_status("SET WIFI");
        setvbuf(stdin, NULL, _IONBF, 0);
        read_line("WiFi SSID", data.ssid, sizeof(data.ssid), false);
        read_line("WiFi password (- for open)", data.password, sizeof(data.password), true);
        if (strcmp(data.password, "-") == 0) data.password[0] = 0;
        struct in_addr addr;
        do
        {
            read_line("PC IPv4", data.ip, sizeof(data.ip), false);
        } while (inet_pton(AF_INET, data.ip, &addr) != 1);
        ESP_ERROR_CHECK(nvs_set_blob(handle, "network", &data, sizeof(data)));
        ESP_ERROR_CHECK(nvs_commit(handle));
        saved = true;
        while (!gpio_get_level(BTN_TALK)) vTaskDelay(pdMS_TO_TICKS(50));
    }
    nvs_close(handle);
    if (saved)
    {
        memcpy(wifi->sta.ssid, data.ssid, sizeof(wifi->sta.ssid));
        memcpy(wifi->sta.password, data.password, sizeof(wifi->sta.password));
        snprintf(server, size, "http://%s:8000", data.ip);
    }
    else
    {
        snprintf(server, size, "%s", CONFIG_BOT_SERVER);
    }
}



