#include <esp_adc/adc_oneshot.h>
#include <esp_adc/adc_cali_scheme.h>
#include <esp_log.h>
#include "define_parameter.h"
#include "sensor_driver.h"

static adc_oneshot_unit_handle_t adc_handle;
static adc_cali_handle_t cali_handle;
static adc_channel_t gas_channel;

void mq6_init(void)
{
    adc_unit_t unit;
    ESP_ERROR_CHECK(adc_oneshot_io_to_channel(GAS_ADC_GPIO, &unit, &gas_channel));
    adc_oneshot_unit_init_cfg_t init = {.unit_id = unit};
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&init, &adc_handle));
    adc_oneshot_chan_cfg_t config = {
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adc_handle, gas_channel, &config));
    adc_cali_curve_fitting_config_t cali = {
        .unit_id = unit,
        .chan = gas_channel,
        .atten = config.atten,
        .bitwidth = config.bitwidth,
    };
    if (adc_cali_create_scheme_curve_fitting(&cali, &cali_handle) != ESP_OK)
    {
        cali_handle = NULL;
        ESP_LOGW("MQ6", "Không hiệu chuẩn được ADC, chỉ trả giá trị raw");
    }
}

void mq6_read_data(SensorData_t *data)
{
    int sum = 0;
    for (int i = 0; i < GAS_SAMPLE_COUNT; i++)
    {
        int raw;
        if (adc_oneshot_read(adc_handle, gas_channel, &raw) != ESP_OK) return;
        sum += raw;
    }
    data->adc_valid = true;
    data->gas_raw = sum / GAS_SAMPLE_COUNT;
    if (!cali_handle) return;
    if (adc_cali_raw_to_voltage(cali_handle, data->gas_raw, &data->adc_mv) != ESP_OK) return;

    // AO trước cầu chia áp R3 33k, R4 22k. Không quy đổi sang ppm khi chưa đo chuẩn.
    data->gas_mv = (data->adc_mv * (GAS_R3_KOHM + GAS_R4_KOHM) + GAS_R4_KOHM / 2) / GAS_R4_KOHM;
    data->voltage_valid = true;
}
