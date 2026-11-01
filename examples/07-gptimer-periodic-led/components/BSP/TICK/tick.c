/* TICK BSP：GPTimer 1 Hz 周期报警，只负责给接收任务发通知。 */
#include "tick.h"

#include "driver/gptimer.h"

static gptimer_handle_t s_timer;

static bool on_alarm(gptimer_handle_t timer,
                     const gptimer_alarm_event_data_t *event, void *arg)
{
    (void)timer;
    (void)event;
    BaseType_t woken = pdFALSE;
    /* GPTimer 回调运行在 ISR，只能用 FromISR 版本。 */
    vTaskNotifyGiveFromISR((TaskHandle_t)arg, &woken);
    /* 驱动按返回值决定是否请求切换任务，无需再 portYIELD_FROM_ISR。 */
    return woken == pdTRUE;
}

void tick_start(TaskHandle_t receiver)
{
    gptimer_new_timer(&(gptimer_config_t){
        .clk_src = GPTIMER_CLK_SRC_DEFAULT,
        .direction = GPTIMER_COUNT_UP,
        .resolution_hz = 1000000, /* 每计数一次 1 us */
    }, &s_timer);

    gptimer_register_event_callbacks(s_timer,
        &(gptimer_event_callbacks_t){.on_alarm = on_alarm}, receiver);

    /* (1000000 - 0) / 1000000 Hz = 1 s。 */
    gptimer_set_alarm_action(s_timer, &(gptimer_alarm_config_t){
        .alarm_count = 1000000,
        .flags.auto_reload_on_alarm = true,
    });

    gptimer_enable(s_timer);
    gptimer_start(s_timer);
}
