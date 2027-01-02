#include <freertos/FreeRTOS.h>
#include <freertos/semphr.h>
#include <driver/gpio.h>
#include <driver/ledc.h>
#include <esp_timer.h>
#include <esp_log.h>

#include "define_parameter.h"
#include "device_control.h"

static const char *TAG = "Device";
static DeviceData_t device;
static SemaphoreHandle_t device_mutex;
static esp_timer_handle_t servo_timer;
static esp_timer_handle_t buzzer_timer;
static bool gas_alarm;
static bool testing_buzzer;

static void stop_servo(void *arg)
{
    xSemaphoreTake(device_mutex, portMAX_DELAY);
    ESP_ERROR_CHECK(ledc_stop(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 0));
    device.servo_running = false;
    xSemaphoreGive(device_mutex);
}

static void update_buzzer(void)
{
    device.buzzer_on = gas_alarm || testing_buzzer;
    ESP_ERROR_CHECK(gpio_set_level(BUZZ_EN, device.buzzer_on));
}

static void stop_test_buzzer(void *arg)
{
    xSemaphoreTake(device_mutex, portMAX_DELAY);
    testing_buzzer = false;
    update_buzzer();
    xSemaphoreGive(device_mutex);
}

void device_init(void)
{
    device_mutex = xSemaphoreCreateMutex();
    ESP_ERROR_CHECK(device_mutex ? ESP_OK : ESP_ERR_NO_MEM);
    gpio_config_t output = {
        .pin_bit_mask = (1ULL << FAN_EN) | (1ULL << LED_GPIO) | (1ULL << BUZZ_EN),
        .mode = GPIO_MODE_OUTPUT,
    };
    ESP_ERROR_CHECK(gpio_set_level(FAN_EN, 0));
    ESP_ERROR_CHECK(gpio_set_level(LED_GPIO, 0));
    ESP_ERROR_CHECK(gpio_set_level(BUZZ_EN, 0));
    ESP_ERROR_CHECK(gpio_config(&output));

    ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .timer_num = LEDC_TIMER_0,
        .duty_resolution = LEDC_TIMER_14_BIT,
        .freq_hz = SERVO_FREQ,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&timer));
    // Chưa phát xung khi khởi động vì chưa biết vị trí cửa
    ledc_channel_config_t channel = {
        .gpio_num = DOOR_PWM,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0,
        .timer_sel = LEDC_TIMER_0,
        .duty = 0,
    };
    ESP_ERROR_CHECK(ledc_channel_config(&channel));
    esp_timer_create_args_t servo = {.callback = stop_servo, .name = "servo"};
    esp_timer_create_args_t buzzer = {.callback = stop_test_buzzer, .name = "buzzer"};
    ESP_ERROR_CHECK(esp_timer_create(&servo, &servo_timer));
    ESP_ERROR_CHECK(esp_timer_create(&buzzer, &buzzer_timer));
}

esp_err_t set_fan(bool on)
{
    xSemaphoreTake(device_mutex, portMAX_DELAY);
    esp_err_t err = gpio_set_level(FAN_EN, on);
    if (err == ESP_OK) device.fan_on = on;
    xSemaphoreGive(device_mutex);
    return err;
}

esp_err_t set_led(bool on)
{
    xSemaphoreTake(device_mutex, portMAX_DELAY);
    esp_err_t err = gpio_set_level(LED_GPIO, on);
    if (err == ESP_OK) device.led_on = on;
    xSemaphoreGive(device_mutex);
    return err;
}

esp_err_t set_door(bool open)
{
    int pulse_us = open ? DOOR_OPEN_US : DOOR_CLOSE_US;
    uint32_t duty = ((1U << 14) * pulse_us * SERVO_FREQ + 500000U) / 1000000U;
    xSemaphoreTake(device_mutex, portMAX_DELAY);
    if (device.servo_running)
    {
        xSemaphoreGive(device_mutex);
        return ESP_ERR_INVALID_STATE;
    }

    esp_err_t err = ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty);
    if (err == ESP_OK) err = ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
    if (err == ESP_OK) err = esp_timer_start_once(servo_timer, SERVO_TIME_MS * 1000ULL);
    if (err == ESP_OK)
    {
        device.servo_running = true;
        device.door = open ? DOOR_OPEN : DOOR_CLOSED;
    }
    else
    {
        ledc_stop(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, 0);
        device.door = DOOR_UNKNOWN;
    }
    xSemaphoreGive(device_mutex);
    ESP_LOGI(TAG, "Servo %d us, %s", pulse_us, esp_err_to_name(err));
    return err;
}

esp_err_t test_buzzer(void)
{
    xSemaphoreTake(device_mutex, portMAX_DELAY);
    esp_err_t err = esp_timer_start_once(buzzer_timer, 200000);
    if (err == ESP_OK)
    {
        testing_buzzer = true;
        update_buzzer();
    }
    xSemaphoreGive(device_mutex);
    return err;
}

void set_gas_alarm(bool alarm)
{
    xSemaphoreTake(device_mutex, portMAX_DELAY);
    gas_alarm = alarm;
    update_buzzer();
    xSemaphoreGive(device_mutex);
}

DeviceData_t get_device_state(void)
{
    xSemaphoreTake(device_mutex, portMAX_DELAY);
    DeviceData_t state = device;
    xSemaphoreGive(device_mutex);
    return state;
}
