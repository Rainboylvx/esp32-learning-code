/*
 * 23-internal-temperature —— 每秒读一次芯片内部温度
 */
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "temp.h"

void app_main(void)
{
    chip_temp_init();
    while (1) {
        float c;
        chip_temp_read(&c);
        ESP_LOGI("temp", "Chip temperature %.2f C", c);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
