/*
 * KEY BSP 实现：按下与松开各消抖一次，靠 s_key_ready 实现「长按只算一次」。
 */
#include "key.h"

#include <stdbool.h>

#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define BOOT_KEY_GPIO GPIO_NUM_0 /* DNESP32S3 V1.2：BOOT 按键按下接地 */

#define KEY_DEBOUNCE_MS 10 /* 机械按键抖动一般在这个量级内结束 */

/* true 表示已经确认按键处于松开状态，可以接收下一次按下。 */
static bool s_key_ready = true;

void key_init(void)
{
    /* 内部上拉：原理图未画外部上拉，松开时 GPIO0 需稳定为高电平。 */
    gpio_config(&(gpio_config_t){
        .pin_bit_mask = 1ULL << BOOT_KEY_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    });

    s_key_ready = true;
}

key_event_t key_scan(void)
{
    const int level = gpio_get_level(BOOT_KEY_GPIO); /* 按下为 0，松开为 1 */

    if (s_key_ready && level == 0) {
        /* 首次读到低电平后等触点稳定，再确认一次才认这次按下。 */
        vTaskDelay(pdMS_TO_TICKS(KEY_DEBOUNCE_MS));

        if (gpio_get_level(BOOT_KEY_GPIO) == 0) {
            s_key_ready = false; /* 锁住本次按下，持续按住不再重复产生事件 */
            return KEY_EVENT_BOOT_PRESS;
        }
    } else if (!s_key_ready && level == 1) {
        /* 松开同样会抖动，确认稳定为高电平后才允许下一次按下。 */
        vTaskDelay(pdMS_TO_TICKS(KEY_DEBOUNCE_MS));

        if (gpio_get_level(BOOT_KEY_GPIO) == 1) {
            s_key_ready = true;
        }
    }

    return KEY_EVENT_NONE;
}
