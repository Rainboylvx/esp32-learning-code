/*
 * 09-event-state-machine —— 按键事件驱动的 LED 状态机
 *
 * 数据通路：key_poll() 采样出「一次稳定按下」-> 主循环按 mode 循环转移
 *           -> 由 mode 与进入时刻推导 LED 该亮还是灭。
 */
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "key.h"
#include "led.h"

typedef enum { MODE_OFF, MODE_ON, MODE_BLINK } mode_t;

void app_main(void)
{
    led_init();
    key_init();
    mode_t mode = MODE_OFF;
    int64_t entered_at = esp_timer_get_time();
    bool previous_on = false;
    TickType_t wake = xTaskGetTickCount();
    while (1) {
        int64_t now = esp_timer_get_time();
        /* 按键事件触发状态转移；长按只算一次，不会连续切换。 */
        if (key_poll(now)) {
            mode = (mode + 1) % 3;
            entered_at = now;
            ESP_LOGI("state", "mode=%d (0=OFF, 1=ON, 2=BLINK)", mode);
        }
        /* 每 500 ms 变一次状态但不阻塞 500 ms；漏拍时按实际时间求相位。 */
        bool on = false;
        if (mode == MODE_ON) {
            on = true; // 打开 
        } else if (mode == MODE_BLINK) {
            // 闪烁
            int64_t elapsed = now - entered_at;
            int64_t half_periods = elapsed / 500000;
            on = (half_periods % 2 == 0);
        }
        // 默认是关闭

        // 模式切换
        if (on != previous_on) {
            led_set(on);
            previous_on = on;
        }
        /* 10 ms 是输入采样节拍，阻塞期间 CPU 可以让给其他任务。 */
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(10));
    }
}
