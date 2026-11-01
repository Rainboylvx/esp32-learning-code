/*
 * LED BSP 实现：板载 LED 的引脚与电平极性都收在这里，换板子通常只改两个宏。
 */
#include "led.h"

#include "driver/gpio.h"

#define LED_GPIO GPIO_NUM_1 /* DNESP32S3 V1.2 板载红色 LED，低电平点亮 */

void led_init(void)
{
    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << LED_GPIO,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,   // 外部电路已定型，不用内部上下拉
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,      // 输出脚不用中断
    };
    gpio_config(&config);
    led_set(false);
}

void led_set(bool on)
{
    gpio_set_level(LED_GPIO, on ? 0 : 1); /* 业务语义 true=亮，硬件是低电平点亮，故取反 */
}
