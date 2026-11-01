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
        if (voltage_read(&raw, &mv)) {
            ESP_LOGI("adc", "raw=%d voltage=%d mV", raw, mv);
        } else {
            ESP_LOGI("adc", "raw=%d (uncalibrated)", raw);
        }
        vTaskDelay(pdMS_TO_TICKS(200));
    }
}
