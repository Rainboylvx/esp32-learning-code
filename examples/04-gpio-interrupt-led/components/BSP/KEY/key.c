/*
 * KEY BSP：BOOT 键的下降沿中断。
 *
 * ISR 只做一件事——把引脚号丢进队列就返回；消抖、等松手这些耗时动作全在
 * key_wait_press() 里、跑在任务上下文，中断因此能保持极短。
 */
#include "key.h"

#include <stdint.h>

#include "driver/gpio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#define BOOT_KEY_GPIO GPIO_NUM_0 /* DNESP32S3 V1.2：BOOT 按键按下接地 */
#define DEBOUNCE_MS 20           /* 机械按键抖动一般在 5~20 ms 内结束 */

/* ISR 与任务之间的单向信箱，队列归本文件私有。 */
static QueueHandle_t s_event_queue;

/* IRAM_ATTR：保证 Flash 被禁用时中断仍能执行。 */
static void IRAM_ATTR key_gpio_isr(void *arg)
{
    uint32_t gpio_num = (uint32_t)(uintptr_t)arg;
    BaseType_t higher_priority_task_woken = pdFALSE;

    /* 中断上下文里只能非阻塞发送。 */
    xQueueSendFromISR(s_event_queue, &gpio_num, &higher_priority_task_woken);
    if (higher_priority_task_woken == pdTRUE) {
        portYIELD_FROM_ISR();
    }
}

void key_init(void)
{
    s_event_queue = xQueueCreate(8, sizeof(uint32_t));

    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << BOOT_KEY_GPIO,
        .mode = GPIO_MODE_INPUT,
        // 原理图未画外部上拉；内部上拉让松开时的 GPIO0 稳定为高电平。
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        // 按下 = 高变低，只在这条边沿上触发中断。
        .intr_type = GPIO_INTR_NEGEDGE,
    };
    gpio_config(&config);

    /* IRAM 标志让中断在 Flash 不可用时仍可运行。 */
    gpio_install_isr_service(ESP_INTR_FLAG_IRAM);
    gpio_isr_handler_add(BOOT_KEY_GPIO, key_gpio_isr, (void *)(uintptr_t)BOOT_KEY_GPIO);
}

bool key_wait_press(void)
{
    uint32_t gpio_num;

    /* portMAX_DELAY：队列为空时不占 CPU，由调度器挂起本任务。 */
    if (xQueueReceive(s_event_queue, &gpio_num, portMAX_DELAY) != pdTRUE) {
        return false;
    }

    /* 边沿到达只说明电平变过，先越过抖动区再确认键真的还按着。 */
    vTaskDelay(pdMS_TO_TICKS(DEBOUNCE_MS));
    if (gpio_get_level(BOOT_KEY_GPIO) != 0) {
        return false;
    }

    /* 阻塞到松手，长按只算一次；松手瞬间也有抖动，同样再消抖一遍。 */
    while (gpio_get_level(BOOT_KEY_GPIO) == 0) {
        vTaskDelay(pdMS_TO_TICKS(DEBOUNCE_MS));
    }
    vTaskDelay(pdMS_TO_TICKS(DEBOUNCE_MS));
    return true;
}
