#include <stdbool.h>

#include "driver/gpio.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define LED_GPIO GPIO_NUM_1 /* DNESP32S3 V1.2 板载红色 LED，低电平点亮 */

static const char *TAG = "led_demo";

/* 原理图：3.3V -> 限流电阻 -> LED -> GPIO1，故输出低电平点亮。 */
static void led_set(bool on)
{
    gpio_set_level(LED_GPIO, on ? 0 : 1);
}

static void led_init(void)
{
    const gpio_config_t config = {
        // pin_bit_mask 每一位对应一个 GPIO，左移 GPIO1 位就是选中 GPIO1。
        .pin_bit_mask = 1ULL << LED_GPIO,
        // LED 只需要输出高低电平，不需要输入功能。
        .mode = GPIO_MODE_OUTPUT,
        // 外部电路已经确定了电平关系，不启用芯片内部上下拉电阻。
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        // 点灯不使用 GPIO 中断。
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&config);
    led_set(false);
}

void app_main(void)
{
    led_init();

    while (1) {
        led_set(true);
        ESP_LOGI(TAG, "LED on");
        vTaskDelay(pdMS_TO_TICKS(500));

        led_set(false);
        ESP_LOGI(TAG, "LED off");
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}
