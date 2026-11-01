/*
 * LED BSP 实现：引脚与电平极性都收在这里，换板子通常只改这个宏。
 */
#include "led.h"

#include "driver/gpio.h"

#define LED_GPIO GPIO_NUM_1 /* DNESP32S3 V1.2 板载红色 LED，低电平点亮 */

void led_init(void)
{
    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << LED_GPIO,
        .mode = GPIO_MODE_OUTPUT,
        // 板上已有完整的 LED 外部电路，不启用内部上下拉电阻。
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        // 点灯不使用 GPIO 中断。
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&config);
    led_set(false);
}

void led_set(bool on)
{
    gpio_set_level(LED_GPIO, on ? 0 : 1); /* 业务语义 true=亮，硬件是低电平点亮，故取反 */
}
