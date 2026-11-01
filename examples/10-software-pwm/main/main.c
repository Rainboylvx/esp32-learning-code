/*
 * 10-software-pwm —— 软件 PWM 的亮度渐变
 *
 * PWM 波形由 SOFT_PWM 组件的中断持续输出，主循环只改目标亮度。
 */
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "soft_pwm.h"

void app_main(void)
{
    soft_pwm_init();
    const unsigned levels[] = {0, 5, 10, 15, 20};
    while (1) {
        for (unsigned i = 0; i < sizeof(levels) / sizeof(levels[0]); ++i) {
            soft_pwm_set(levels[i]);
            ESP_LOGI("soft_pwm", "logical brightness=%u%%", levels[i] * 5);
            /* 只控制示范档位的停留时间，PWM 本身在中断里继续。 */
            vTaskDelay(pdMS_TO_TICKS(1500));
        }
    }
}
