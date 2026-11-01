/*
 * 19-adc-calibration —— 采集模拟电压并换算成已校准的毫伏值。
 */
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "voltage.h"

void app_main(void)
{
    voltage_init();

    while (1) {
        int raw, mv;
        esp_err_t err = voltage_read(&raw, &mv);
        if (err == ESP_OK) {
            ESP_LOGI("adc", "raw=%d voltage=%d mV", raw, mv);
        } else if (err == ESP_ERR_NOT_SUPPORTED) {
            ESP_LOGI("adc", "raw=%d (no calibration data)", raw);
        } else {
            ESP_LOGW("adc", "read failed: %s", esp_err_to_name(err));
        }
        vTaskDelay(pdMS_TO_TICKS(200));
    }
}
