#include <stdbool.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "key.h"
#include "led.h"

#define KEY_SCAN_INTERVAL_MS 10 /* 轮询节拍：够快又让出 CPU 给其他任务 */

static const char *TAG = "key_demo";

void app_main(void)
{
    bool led_on = false;

    led_init();
    key_init();
    ESP_LOGI(TAG, "Ready: press BOOT to toggle LED");

    while (1) {
        if (key_scan() == KEY_EVENT_BOOT_PRESS) {
            led_on = !led_on;
            led_set(led_on);
            ESP_LOGI(TAG, "BOOT pressed, LED %s", led_on ? "on" : "off");
        }

        vTaskDelay(pdMS_TO_TICKS(KEY_SCAN_INTERVAL_MS));
    }
}
