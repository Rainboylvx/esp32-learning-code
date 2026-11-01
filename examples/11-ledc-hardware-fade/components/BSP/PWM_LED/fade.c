#include "fade.h"
#include "driver/ledc.h"

static bool IRAM_ATTR fade_done(const ledc_cb_param_t *event, void *arg)
{
    (void)event;
    BaseType_t woken = pdFALSE;
    // 渐变完成回调在 ISR；只通知任务，由任务启动下一段渐变。
    vTaskNotifyGiveFromISR((TaskHandle_t)arg, &woken);
    return woken == pdTRUE;
}

void fade_init(TaskHandle_t receiver)
{
    ledc_fade_func_install(0);
    ledc_cb_register(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0,
                     &(ledc_cbs_t){.fade_cb = fade_done}, receiver);
}

void fade_to(uint32_t brightness, int duration_ms)
{
    // 越界亮度或零时长直接忽略，否则暂停/继续的逻辑状态会与实际 PWM 脱节。
    if (brightness > PWM_LED_MAX || duration_ms <= 0) return;
    ledc_set_fade_with_time(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, brightness, duration_ms);
    ledc_fade_start(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, LEDC_FADE_NO_WAIT);
}

void fade_stop(void)
{
    // ESP32-S3 支持中止 NO_WAIT 渐变；停止后才允许设置新的占空比。
    ledc_fade_stop(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}
