#include <stdio.h>
#include <string.h>
#include <freertos/FreeRTOS.h>
#include <freertos/task.h>
#include <esp_system.h>
#include <nvs.h>

#include "setup_network.h"

typedef struct {
    char ssid[33];
    char password[64];
    HomeKey_t key;
} NetworkData_t;

static void read_line(const char *label, char *value, size_t size, bool hidden)
{
    printf("%s", label);
    fflush(stdout);
    size_t count = 0;
    memset(value, 0, size);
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
            if (!count) continue;
            printf("\n");
            if (count < size)
            {
                memset(value + count, 0, size - count);
                return;
            }
            count = 0;
            printf("Quá dài, nhập lại %s", label);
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

static void read_key(const char *label, char *key)
{
    while (1)
    {
        read_line(label, key, API_KEY_SIZE, true);
        if (valid_key(key)) return;
        printf("Dùng 16 đến 64 ký tự ASCII, không có khoảng trắng.\n");
    }
}

static void save_network_config(NetworkData_t *data)
{
    read_line("WiFi SSID > ", data->ssid, sizeof(data->ssid), false);
    read_line("WiFi password (- for open) > ", data->password, sizeof(data->password), true);
    if (!strcmp(data->password, "-")) data->password[0] = 0;
    read_key("X-API-Key > ", data->key.api_key);
    do
    {
        read_key("X-Door-Key (khác X-API-Key) > ", data->key.door_key);
    } while (!strcmp(data->key.api_key, data->key.door_key));

    nvs_handle_t handle;
    ESP_ERROR_CHECK(nvs_open("home", NVS_READWRITE, &handle));
    ESP_ERROR_CHECK(nvs_set_blob(handle, "network", data, sizeof(*data)));
    ESP_ERROR_CHECK(nvs_commit(handle));
    nvs_close(handle);
    printf("Đã lưu cấu hình Home vào NVS.\n");
}

void load_network_config(wifi_config_t *wifi, HomeKey_t *key)
{
    NetworkData_t data = {0};
    size_t size = sizeof(data);
    nvs_handle_t handle;
    ESP_ERROR_CHECK(nvs_open("home", NVS_READWRITE, &handle));
    esp_err_t err = nvs_get_blob(handle, "network", &data, &size);
    nvs_close(handle);
    if (err != ESP_OK || size != sizeof(data)) save_network_config(&data);
    memcpy(wifi->sta.ssid, data.ssid, sizeof(wifi->sta.ssid));
    memcpy(wifi->sta.password, data.password, sizeof(wifi->sta.password));
    *key = data.key;
}

void setup_network_task(void *pvParameters)
{
    printf("Gõ setup rồi Enter qua USB để đổi WiFi và khóa HTTP.\n");
    char command[16];
    while (1)
    {
        read_line("", command, sizeof(command), false);
        if (strcmp(command, "setup")) continue;
        NetworkData_t data = {0};
        save_network_config(&data);
        esp_restart();
    }
}
