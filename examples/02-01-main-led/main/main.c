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
    /* 输出脚不需要内部上下拉，也不产生中断；未写的字段由指定初始化自动清零。 */
    gpio_config(&(gpio_config_t){
        .pin_bit_mask = 1ULL << LED_GPIO,
        .mode = GPIO_MODE_OUTPUT,
    });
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
