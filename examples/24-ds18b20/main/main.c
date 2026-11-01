/*
 * 24-ds18b20 —— 用单总线读 DS18B20，每秒打印一次摄氏度。
 */
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#include "onewire.h"

void app_main(void)
{
    ds_init();

    while (1) {
        float temperature;
        if (ds_read(&temperature)) {
            ESP_LOGI("ds18b20", "temperature=%.4f C", temperature);
        } else {
            ESP_LOGW("ds18b20", "read failed");
        }
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
