#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <cJSON.h>
#include "http_home.h"
#include "esp_http_server.h"
#include "device_control.h"
#include "sensor_data.h"

static httpd_uri_t routes[6];
static int route_count;
static SensorData_t data;
static DeviceData_t device;
static HomeKey_t key = {"test-key-12345678", "test-door-12345678"};

SensorData_t get_sensor_data(void) { return data; }
DeviceData_t get_device_state(void) { return device; }
int set_fan(bool on) { device.fan_on = on; return ESP_OK; }
int set_led(bool on) { device.led_on = on; return ESP_OK; }
int test_buzzer(void) { device.buzzer_on = true; return ESP_OK; }
int set_door(bool open)
{
    if (device.servo_running) return ESP_ERR_INVALID_STATE;
    device.door = open ? DOOR_OPEN : DOOR_CLOSED;
    device.servo_running = true;
    return ESP_OK;
}

int httpd_start(httpd_handle_t *server, httpd_config_t *config)
{
    *server = routes;
    return ESP_OK;
}

int httpd_register_uri_handler(httpd_handle_t server, const httpd_uri_t *api)
{
    assert(route_count < 6);
    routes[route_count++] = *api;
    return ESP_OK;
}

int httpd_req_get_hdr_value_str(httpd_req_t *req, const char *name, char *out, size_t size)
{
    const char *value = !strcmp(name, "X-API-Key") ? req->key :
                        !strcmp(name, "X-Door-Key") ? req->door : req->type;
    if (!value || strlen(value) >= size) return ESP_FAIL;
    strcpy(out, value);
    return ESP_OK;
}

int httpd_req_recv(httpd_req_t *req, char *buf, size_t size)
{
    if (size > 3) size = 3; // Mô phỏng JSON đến thành nhiều phần
    memcpy(buf, req->body + req->offset, size);
    req->offset += size;
    return size;
}

void httpd_resp_set_status(httpd_req_t *req, const char *status) { req->status = atoi(status); }
int httpd_resp_sendstr(httpd_req_t *req, const char *body)
{
    assert(strlen(body) < sizeof(req->response));
    strcpy(req->response, body);
    return ESP_OK;
}

static void request(const char *uri, const char *body, const char *api, const char *door,
                    const char *type, int expected, const char *field)
{
    for (int i = 0; i < route_count; i++)
    {
        if (strcmp(routes[i].uri, uri)) continue;
        assert(routes[i].method == (body ? HTTP_POST : HTTP_GET));
        httpd_req_t req = {
            .user_ctx = routes[i].user_ctx, .key = api, .door = door, .type = type,
            .body = body, .content_len = body ? strlen(body) : 0, .status = 200,
        };
        routes[i].handler(&req);
        assert(req.status == expected);
        cJSON *result = cJSON_Parse(req.response);
        assert(result && (cJSON_IsTrue(cJSON_GetObjectItem(result, "success")) == (expected == 200)));
        if (field) assert(strstr(req.response, field));
        cJSON_Delete(result);
        return;
    }
    assert(0);
}

static void test_sensor(void)
{
    uint8_t bytes[] = {65, 3, 28, 5, 101};
    uint16_t pulse[40];
    for (int i = 0; i < 40; i++)
        pulse[i] = bytes[i / 8] & (128 >> (i % 8)) ? 70 : 26;
    assert(!decode_dht11(pulse, 39, &data));
    assert(decode_dht11(pulse, 40, &data));
    assert(data.temperature == 28.5f && data.humidity > 65.2f && data.humidity < 65.4f);
    pulse[39] = 26;
    assert(!decode_dht11(pulse, 40, &data));
    assert(!check_gas_alarm(3000, 0, 100, false));
    assert(check_gas_alarm(2000, 2000, 100, false));
    assert(check_gas_alarm(1950, 2000, 100, true));
    assert(!check_gas_alarm(1900, 2000, 100, true));
    data.dht_valid = true;
    data.sample_time_ms = 5500;
}

int main(void)
{
    assert(!valid_key("short"));
    assert(start_webserver(&key) == ESP_OK && route_count == 6);
    const char *json = "application/json";
    const char *on = "{\"state\":\"ON\"}";
    const char *open = "{\"state\":\"OPEN\"}";
    request("/api/status", NULL, NULL, NULL, NULL, 401, NULL);
    request("/api/status", NULL, key.api_key, NULL, NULL, 200, "\"door\":\"UNKNOWN\"");
    request("/api/sensors", NULL, key.api_key, NULL, NULL, 200, "\"temperature\":null");
    test_sensor();
    request("/api/sensors", NULL, key.api_key, NULL, NULL, 200, "\"temperature\":28.5");
    request("/api/fan", on, "wrong", NULL, json, 401, NULL);
    request("/api/fan", on, key.api_key, NULL, "text/plain", 415, NULL);
    char big[130];
    memset(big, 'x', 129);
    big[129] = 0;
    request("/api/fan", big, key.api_key, NULL, json, 413, NULL);
    const char *bad[] = {"", "{", "null", "[]", open, "{\"state\":1}", "{\"state\":\"ON\"}x",
                         "{\"state\":\"ON\",\"state\":\"OFF\"}", "{\"state\":\"ON\\u0000\"}",
                         "{\"state\":\"ON\",\"x\":0}", "{\"state\":\"on\"}"};
    for (int i = 0; i < sizeof(bad) / sizeof(bad[0]); i++)
        request("/api/fan", bad[i], key.api_key, NULL, json, 400, NULL);
    assert(!device.fan_on);
    request("/api/fan", on, key.api_key, NULL, json, 200, "\"state\":\"ON\"");
    request("/api/led", on, key.api_key, NULL, "application/json; charset=utf-8", 200, NULL);
    request("/api/buzzer", "{\"state\":\"TEST\"}", key.api_key, NULL, json, 200, NULL);
    assert(device.fan_on && device.led_on && device.buzzer_on);
    request("/api/door", open, key.api_key, NULL, json, 403, NULL);
    request("/api/door", open, key.api_key, key.api_key, json, 403, NULL);
    assert(device.door == DOOR_UNKNOWN);
    request("/api/door", open, key.api_key, key.door_key, json, 200, NULL);
    request("/api/door", "{\"state\":\"CLOSE\"}", key.api_key, key.door_key, json, 409, NULL);
    assert(device.door == DOOR_OPEN);
    puts("Home HTTP, DHT11, MQ-6 logic OK");
}
