/*
 * 04-gpio-interrupt-led —— GPIO 外部中断控制 LED
 *
 * 数据通路：BOOT 键(GPIO0) 下降沿 -> key_gpio_isr() 投递队列
 *           -> key_task() 消抖、等松手、翻转 LED。
 *
 * 重点是这条分工线：ISR 里不延时、不打日志、不碰外设，耗时动作全在任务里。
 */
#include <stdbool.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "key.h"
#include "led.h"

static const char *TAG = "gpio_interrupt_demo";

/* 每收到一次真实按键就翻转一次 LED。 */
static void key_task(void *arg)
{
    (void)arg;
    bool led_on = false;

    while (1) {
        if (!key_wait_press()) {
            continue; /* 抖动造成的假事件，丢掉 */
        }
        led_on = !led_on;
        led_set(led_on);
        ESP_LOGI(TAG, "BOOT press, LED %s", led_on ? "on" : "off");
    }
}

void app_main(void)
{
    led_init();
    key_init(); /* 装好中断，此后的按键事件由队列转交给 key_task */
    xTaskCreate(key_task, "key_task", 3072, NULL, 5, NULL);

    ESP_LOGI(TAG, "Ready: press BOOT to toggle LED");
}
