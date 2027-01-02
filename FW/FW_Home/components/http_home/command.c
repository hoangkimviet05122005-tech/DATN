#include <string.h>
#include <cJSON.h>
#include "command.h"

bool valid_key(const char *key)
{
    size_t len = strlen(key);
    if (len < 16 || len > 64) return false;
    for (size_t i = 0; i < len; i++)
    {
        if (key[i] < 33 || key[i] > 126) return false;
    }
    return true;
}

const char *read_command(Device_t device, const char *body, size_t len)
{
    // Chỉ nhận một trường state. Không nhận escape, khóa trùng hoặc chuỗi có NUL.
    bool object_started = false;
    for (size_t i = 0; i < len; i++)
    {
        if (body[i] == '\\' || body[i] == '[' || !body[i]) return NULL;
        if (body[i] == '{')
        {
            if (object_started) return NULL;
            object_started = true;
        }
        if ((unsigned char)body[i] < 32 && !strchr(" \r\n\t", body[i])) return NULL;
    }
    cJSON *root = cJSON_ParseWithLengthOpts(body, len + 1, NULL, true);
    const cJSON *state = cJSON_GetObjectItemCaseSensitive(root, "state");
    const char *result = NULL;
    if (cJSON_IsObject(root) && cJSON_GetArraySize(root) == 1 && cJSON_IsString(state))
    {
        const char *value = state->valuestring;
        if (device == DEVICE_DOOR)
        {
            if (!strcmp(value, "OPEN")) result = "OPEN";
            if (!strcmp(value, "CLOSE")) result = "CLOSE";
        }
        else if (device == DEVICE_BUZZER)
        {
            if (!strcmp(value, "TEST")) result = "TEST";
        }
        else if (device == DEVICE_FAN || device == DEVICE_LED)
        {
            if (!strcmp(value, "ON")) result = "ON";
            if (!strcmp(value, "OFF")) result = "OFF";
        }
    }
    cJSON_Delete(root);
    return result;
}
