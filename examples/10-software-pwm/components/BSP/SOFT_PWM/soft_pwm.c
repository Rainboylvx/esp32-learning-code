/*
 * SOFT_PWM BSP：用 GPTimer 报警中断在 GPIO1 上软件合成 100 Hz PWM。
 *
 * 一个周期切成 SOFT_PWM_SLOTS 个等长槽，报警即换一次槽并重设电平；
 * 占空比只在周期边界生效，避免改到一半造成畸形脉冲。
 */
#include "soft_pwm.h"

#include "driver/gpio.h"
#include "driver/gptimer.h"
#include "freertos/FreeRTOS.h"

#define PWM_GPIO GPIO_NUM_1 /* DNESP32S3 V1.2 板载红色 LED，低电平点亮 */

static gptimer_handle_t s_timer;
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
static unsigned s_pending, s_active, s_phase;

static bool on_slot(gptimer_handle_t timer,
                    const gptimer_alarm_event_data_t *data, void *arg)
{
    (void)timer; (void)data; (void)arg;
    if (s_phase == 0) {
        portENTER_CRITICAL_ISR(&s_lock);
        s_active = s_pending;
        portEXIT_CRITICAL_ISR(&s_lock);
    }
    /* 低电平点亮：亮的槽输出 0。 */
    gpio_set_level(PWM_GPIO, s_phase < s_active ? 0 : 1);
    s_phase = (s_phase + 1) % SOFT_PWM_SLOTS;
    return false; /* 没有唤醒任务 */
}

void soft_pwm_set(unsigned slots_on)
{
    if (slots_on > SOFT_PWM_SLOTS) return; /* 越界会让槽比较失去意义，直接忽略 */
    /* ESP32-S3 是双核；volatile 不能代替任务与 ISR 之间的互斥。 */
    portENTER_CRITICAL(&s_lock);
    s_pending = slots_on;
    portEXIT_CRITICAL(&s_lock);
}

void soft_pwm_init(void)
{
    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << PWM_GPIO,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,   // 外部电路已定型，不用内部上下拉
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,      // 输出脚不用中断
    };
    gpio_config(&config);
    gpio_set_level(PWM_GPIO, 1); /* 先熄灯再启动定时器 */

    gptimer_new_timer(&(gptimer_config_t){
        .clk_src = GPTIMER_CLK_SRC_DEFAULT,
        .direction = GPTIMER_COUNT_UP,
        .resolution_hz = 1000000, /* 每计数一次 1 us */
    }, &s_timer);

    gptimer_register_event_callbacks(s_timer,
        &(gptimer_event_callbacks_t){.on_alarm = on_slot}, NULL);

    /* 500 us / 槽 × 20 槽 = 10 ms / 周期，即 100 Hz PWM。 */
    gptimer_set_alarm_action(s_timer, &(gptimer_alarm_config_t){
        .alarm_count = 500,
        .flags.auto_reload_on_alarm = true,
    });

    gptimer_enable(s_timer);
    gptimer_start(s_timer);
}
