/*
 * 11-ledc-hardware-fade —— LEDC 硬件渐变，BOOT 键暂停/继续。
 * 渐变由硬件执行，完成时 ISR 回调通知任务；任务只决定下一段往哪儿渐。
 */
#include "esp_log.h"
#include "esp_timer.h"
#include "fade.h"
#include "key.h"

void app_main(void)
{
    pwm_led_init();
    key_init();
    fade_init(xTaskGetCurrentTaskHandle()); // 完成通知投递给本任务
    bool running = true;
    uint32_t target = PWM_LED_MAX;
    fade_to(target, 1000);
    TickType_t wake = xTaskGetTickCount();
    while (1) {
        bool pressed = key_poll(esp_timer_get_time());
        if (pressed) {
            // 先终止旧渐变，再清除已排队的完成通知，防止误启动下一段。
            fade_stop();
            ulTaskNotifyTake(pdTRUE, 0);
            running = !running;
            if (running) {
                // 从暗端重新开始，避免暂停恰好落在终点时发起零距离渐变。
                pwm_led_set(0);
                target = PWM_LED_MAX;
                fade_to(target, 1000);
            }
            ESP_LOGI("fade", "%s", running ? "restart" : "paused");
        } else if (ulTaskNotifyTake(pdTRUE, 0) && running) {
            target = target == PWM_LED_MAX ? 0 : PWM_LED_MAX;
            fade_to(target, 1000);
        }
        // PWM 和渐变由硬件继续执行；任务每 10 ms 检查按键和完成事件。
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(10));
    }
}
