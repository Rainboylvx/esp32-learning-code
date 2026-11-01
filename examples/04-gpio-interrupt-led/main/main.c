/*
 * 04-gpio-interrupt-led —— GPIO 外部中断控制 LED
 *
 * 数据通路（中断 -> 队列 -> 任务）：
 *   BOOT 键(GPIO0) 下降沿
 *     -> key_gpio_isr()  中断上下文，只做一次 xQueueSendFromISR
 *     -> s_key_events    FreeRTOS 队列，把中断和业务逻辑解耦
 *     -> key_task()      任务上下文，消抖、等松手、翻转 LED
 *
 * 设计要点：ISR 里不延时、不打日志、不碰外设；耗时动作全放到任务里做，
 * 中断响应因此足够短，也不会阻塞其他中断和调度器。
 */
#include <stdbool.h>
#include <stdint.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include "key.h"
#include "led.h"

static const char *TAG = "gpio_interrupt_demo";

/* 队列最多暂存 8 个尚未处理的按键事件；人的按键速度远用不满。 */
#define EVENT_QUEUE_LENGTH 8

#define TASK_STACK_SIZE 3072 /* IDF 中 xTaskCreate() 的栈单位是字节 */
#define TASK_PRIORITY 5

/* ISR 与任务之间的队列：一个往里投，一个从里取。 */
static QueueHandle_t s_key_events;

/* 每收到一次真实按键就翻转一次 LED。 */
static void key_task(void *arg)
{
    (void)arg;
    uint32_t gpio_num;
    bool led_on = false;

    while (1) {
        /* 队列为空时本任务挂起，不占 CPU，由 ISR 投递事件唤醒。 */
        if (xQueueReceive(s_key_events, &gpio_num, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        /* 边沿不一定是一次真按下；消抖与等松手交给 BSP。 */
        if (!key_confirm_press()) {
            continue;
        }
        led_on = !led_on;
        led_set(led_on);
        ESP_LOGI(TAG, "BOOT press, LED %s", led_on ? "on" : "off");
    }
}

void app_main(void)
{
    led_init();

    /* 1) 建队列：ISR 往里投递引脚号，任务从这里取事件。 */
    s_key_events = xQueueCreate(EVENT_QUEUE_LENGTH, sizeof(uint32_t));

    /* 2) 装中断，并把队列交给 BSP —— ISR 由此知道往哪儿投。 */
    key_init(s_key_events);

    /* 3) 消费者任务：阻塞在队列上，等 ISR 唤醒。 */
    xTaskCreate(key_task, "key_task", TASK_STACK_SIZE, NULL, TASK_PRIORITY, NULL);

    ESP_LOGI(TAG, "Ready: press BOOT to toggle LED");
}
