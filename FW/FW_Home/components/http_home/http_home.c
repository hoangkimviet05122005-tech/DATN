#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <esp_http_server.h>
#include <esp_timer.h>
#include <esp_log.h>

#include "http_home.h"
#include "command.h"
#include "sensor.h"
#include "device_control.h"

static const char *TAG = "HttpHome";
static HomeKey_t home_key;
static httpd_handle_t server;
static const char *device_name[] = {"fan", "door", "led", "buzzer"};

static const char *json_bool(bool value)
{
    return value ? "true" : "false";
}

static esp_err_t send_json(httpd_req_t *req, const char *json)
{
    httpd_resp_set_type(req, "application/json");
    httpd_resp_set_hdr(req, "Cache-Control", "no-store");
    return httpd_resp_sendstr(req, json);
}

static esp_err_t send_error(httpd_req_t *req, const char *status, const char *message)
{
    char body[112];
    snprintf(body, sizeof(body), "{\"success\":false,\"error\":\"%s\"}", message);
    httpd_resp_set_status(req, status);
    httpd_resp_set_hdr(req, "Connection", "close");
    send_json(req, body);
    // Đóng phiên nếu còn dữ liệu yêu cầu chưa đọc
    return ESP_FAIL;
}

static bool check_key(httpd_req_t *req, const char *name, const char *expected)
{
    char key[API_KEY_SIZE] = {0};
    if (httpd_req_get_hdr_value_str(req, name, key, sizeof(key)) != ESP_OK) return false;
    size_t len = strlen(expected);
    if (strlen(key) != len) return false;
    unsigned diff = 0;
    for (size_t i = 0; i < len; i++) diff |= key[i] ^ expected[i];
    return diff == 0;
}

static bool authorized(httpd_req_t *req)
{
    return check_key(req, "X-API-Key", home_key.api_key);
}

static esp_err_t status_handler(httpd_req_t *req)
{
    if (!authorized(req)) return send_error(req, "401 Unauthorized", "api_key");
    DeviceData_t data = get_device_state();
    const char *door = "UNKNOWN";
    if (data.door == DOOR_OPEN) door = "OPEN";
    if (data.door == DOOR_CLOSED) door = "CLOSE";
    char body[256];
    snprintf(body, sizeof(body),
             "{\"success\":true,\"fan\":\"%s\",\"led\":\"%s\",\"door\":\"%s\","
             "\"servo_running\":%s,\"door_verified\":false,\"buzzer\":\"%s\",\"uptime_s\":%llu}",
             data.fan_on ? "ON" : "OFF", data.led_on ? "ON" : "OFF", door,
             json_bool(data.servo_running), data.buzzer_on ? "ON" : "OFF",
             (unsigned long long)(esp_timer_get_time() / 1000000));
    return send_json(req, body);
}

static esp_err_t sensors_handler(httpd_req_t *req)
{
    if (!authorized(req)) return send_error(req, "401 Unauthorized", "api_key");
    SensorData_t data = get_sensor_data();
    char temp[16] = "null", humidity[16] = "null", raw[16] = "null";
    char adc_mv[16] = "null", gas_mv[16] = "null", age[24] = "null";
    if (data.dht_valid)
    {
        snprintf(temp, sizeof(temp), "%.1f", data.temperature);
        snprintf(humidity, sizeof(humidity), "%.1f", data.humidity);
    }
    if (data.adc_valid) snprintf(raw, sizeof(raw), "%d", data.gas_raw);
    if (data.voltage_valid)
    {
        snprintf(adc_mv, sizeof(adc_mv), "%d", data.adc_mv);
        snprintf(gas_mv, sizeof(gas_mv), "%d", data.gas_mv);
    }
    if (data.sample_time_ms)
        snprintf(age, sizeof(age), "%lld", (long long)(esp_timer_get_time() / 1000 - data.sample_time_ms));

    char body[512];
    snprintf(body, sizeof(body),
             "{\"success\":true,\"temperature\":%s,\"humidity\":%s,\"dht_valid\":%s,"
             "\"gas_raw\":%s,\"adc_mv\":%s,\"gas_mv\":%s,\"gas_ready\":%s,"
             "\"gas_threshold_mv\":%d,\"gas_alarm\":%s,\"sample_age_ms\":%s}",
             temp, humidity, json_bool(data.dht_valid), raw, adc_mv, gas_mv,
             json_bool(data.gas_ready), GAS_THRESHOLD_MV, json_bool(data.gas_alarm), age);
    return send_json(req, body);
}

static esp_err_t control_handler(httpd_req_t *req)
{
    Device_t device = *(const Device_t *)req->user_ctx;
    if (!authorized(req)) return send_error(req, "401 Unauthorized", "api_key");
    if (device == DEVICE_DOOR && !check_key(req, "X-Door-Key", home_key.door_key))
        return send_error(req, "403 Forbidden", "door_key");

    char type[64];
    if (httpd_req_get_hdr_value_str(req, "Content-Type", type, sizeof(type)) != ESP_OK ||
        strncasecmp(type, "application/json", 16) || (type[16] && type[16] != ';'))
        return send_error(req, "415 Unsupported Media Type", "application_json_required");

    char body[129];
    if (!req->content_len) return send_error(req, "400 Bad Request", "empty_body");
    if (req->content_len >= sizeof(body))
        return send_error(req, "413 Payload Too Large", "body_too_large");
    size_t received = 0;
    int64_t start = esp_timer_get_time();
    while (received < req->content_len)
    {
        int size = httpd_req_recv(req, body + received, req->content_len - received);
        if (size <= 0 || esp_timer_get_time() - start > 3000000)
            return send_error(req, "408 Request Timeout", "read_failed");
        received += size;
    }
    body[received] = 0;
    const char *state = read_command(device, body, received);
    if (!state) return send_error(req, "400 Bad Request", "invalid_state");

    esp_err_t err;
    switch (device)
    {
        case DEVICE_FAN: err = set_fan(!strcmp(state, "ON")); break;
        case DEVICE_LED: err = set_led(!strcmp(state, "ON")); break;
        case DEVICE_DOOR: err = set_door(!strcmp(state, "OPEN")); break;
        case DEVICE_BUZZER: err = test_buzzer(); break;
        default: return send_error(req, "404 Not Found", "device");
    }
    if (err == ESP_ERR_INVALID_STATE) return send_error(req, "409 Conflict", "busy");
    if (err != ESP_OK) return send_error(req, "500 Internal Server Error", "device_error");
    ESP_LOGI(TAG, "%s %s", device_name[device], state);
    snprintf(body, sizeof(body), "{\"device\":\"%s\",\"state\":\"%s\",\"success\":true}",
             device_name[device], state);
    return send_json(req, body);
}

esp_err_t start_webserver(const HomeKey_t *key)
{
    if (server) return ESP_OK;
    if (!valid_key(key->api_key) || !valid_key(key->door_key) || !strcmp(key->api_key, key->door_key))
        return ESP_ERR_INVALID_ARG;
    home_key = *key;
    static Device_t fan = DEVICE_FAN, door = DEVICE_DOOR, led = DEVICE_LED, buzzer = DEVICE_BUZZER;
    const httpd_uri_t api[] = {
        {.uri = "/api/status", .method = HTTP_GET, .handler = status_handler},
        {.uri = "/api/sensors", .method = HTTP_GET, .handler = sensors_handler},
        {.uri = "/api/fan", .method = HTTP_POST, .handler = control_handler, .user_ctx = &fan},
        {.uri = "/api/door", .method = HTTP_POST, .handler = control_handler, .user_ctx = &door},
        {.uri = "/api/led", .method = HTTP_POST, .handler = control_handler, .user_ctx = &led},
        {.uri = "/api/buzzer", .method = HTTP_POST, .handler = control_handler, .user_ctx = &buzzer},
    };
    httpd_config_t config = HTTPD_DEFAULT_CONFIG();
    config.stack_size = 6144;
    config.recv_wait_timeout = 3;
    config.send_wait_timeout = 3;
    config.lru_purge_enable = true;
    esp_err_t err = httpd_start(&server, &config);
    if (err != ESP_OK)
    {
        server = NULL;
        return err;
    }
    for (size_t i = 0; i < sizeof(api) / sizeof(api[0]); i++)
    {
        err = httpd_register_uri_handler(server, &api[i]);
        if (err != ESP_OK)
        {
            httpd_stop(server);
            server = NULL;
            return err;
        }
    }
    ESP_LOGI(TAG, "HTTP server port %d", config.server_port);
    return ESP_OK;
}
