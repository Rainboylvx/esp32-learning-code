/*
 * 25-dht11 —— 每两秒按严格时序读一次 DHT11 的温湿度。
 */
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#include "dht.h"

void app_main(void)
{
    dht_init();
    vTaskDelay(pdMS_TO_TICKS(1000)); /* 上电稳定时间。 */

    while (1) {
        float temperature, humidity;
        esp_err_t err = dht_read(&temperature, &humidity);
        if (err == ESP_OK) {
            ESP_LOGI("dht11", "temperature=%.1f C humidity=%.1f %%", temperature, humidity);
        } else {
            ESP_LOGW("dht11", "read failed: %s", esp_err_to_name(err));
        }
        vTaskDelay(pdMS_TO_TICKS(2000)); /* DHT11 不适合高速采样。 */
    }
}
