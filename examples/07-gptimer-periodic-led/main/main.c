/*
 * 07-gptimer-periodic-led —— GPTimer 周期中断通知
 *
 * 数据通路：gptimer 1 Hz 报警(ISR) -> 任务通知 -> app_main 循环翻转 LED。
 */
#include <inttypes.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "led.h"
#include "tick.h"

void app_main(void)
{
    led_init();
    // ? 第一次遇到: xTaskGetCurrentTaskHandle
    // main 函数也是一个 task ?
    tick_start(xTaskGetCurrentTaskHandle()); /* 通知发到当前任务，句柄须一直有效 */
    bool on = false;
    int64_t previous = esp_timer_get_time();
    while (1) {
        /* 阻塞让出 CPU；通知计数保留「任务暂时没空」期间收到的次数。 */
        uint32_t count = ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        if (count & 1U) on = !on; /* 奇数次报警才翻转，偶数次相互抵消 */
        led_set(on);
        int64_t now = esp_timer_get_time();
        ESP_LOGI("gptimer", "alarms=%" PRIu32 ", task interval=%" PRId64
                 " us, LED=%d", count, now - previous, on);
        previous = now;
    }
}
