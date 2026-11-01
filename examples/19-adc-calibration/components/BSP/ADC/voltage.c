/*
 * ADC BSP：连续采样 16 次取平均，再按 curve fitting 校准曲线换算成毫伏。
 *
 * 数据通路：adc_oneshot 读 raw -> 16 次平均 -> adc_cali_raw_to_voltage() -> 毫伏。
 */
#include "voltage.h"

#include "sdkconfig.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static adc_oneshot_unit_handle_t s_unit;
static adc_cali_handle_t s_calibration; /* 建不起来时为 NULL，此时只能给 raw。 */

void voltage_init(void)
{
    adc_oneshot_new_unit(&(adc_oneshot_unit_init_cfg_t){.unit_id = ADC_UNIT_1}, &s_unit);
    adc_oneshot_config_channel(s_unit, CONFIG_LESSON_ADC_CHANNEL,
        &(adc_oneshot_chan_cfg_t){.atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT});

    /* curve fitting 用出厂 eFuse 里逐芯片的校准值，比线性标定更贴近真实曲线。 */
    esp_err_t result = adc_cali_create_scheme_curve_fitting(
        &(adc_cali_curve_fitting_config_t){
            .unit_id = ADC_UNIT_1,
            .chan = CONFIG_LESSON_ADC_CHANNEL,
            .atten = ADC_ATTEN_DB_12,
            .bitwidth = ADC_BITWIDTH_DEFAULT,
        },
        &s_calibration);
    if (result != ESP_OK)
        ESP_LOGW("adc", "Calibration unavailable: %s; raw only", esp_err_to_name(result));
    /* 校准不可用时仍允许读取 raw，因此这里不视为初始化失败。 */
}

esp_err_t voltage_read(int *raw, int *millivolts)
{
    int sum = 0;
    for (int i = 0; i < 16; i++) {
        int value;
        esp_err_t err = adc_oneshot_read(s_unit, CONFIG_LESSON_ADC_CHANNEL, &value);
        if (err != ESP_OK) {
            return err;
        }
        sum += value;
        vTaskDelay(pdMS_TO_TICKS(1)); /* 分散采样并让出 CPU。 */
    }

    int average = sum / 16, mv = 0;
    *raw = average;
    *millivolts = 0;
    if (s_calibration == NULL) {
        return ESP_ERR_NOT_SUPPORTED; /* 没有校准曲线，raw 仍然可用。 */
    }

    esp_err_t err = adc_cali_raw_to_voltage(s_calibration, average, &mv);
    if (err == ESP_OK) {
        *millivolts = mv;
    }
    return err;
}
