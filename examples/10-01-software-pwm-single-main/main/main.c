/*
 * 10-01-software-pwm-single-main —— 软件 PWM 的亮度渐变（单文件版）
 *
 * 波形由 GPTimer 报警中断持续输出，app_main() 所在的任务只负责「改目标亮度」，
 * 所以任务睡在 vTaskDelay() 里时，LED 的 100 Hz 方波照旧不停。
 *
 * 数据通路：soft_pwm_set() 写入 s_pending
 *           -> 周期边界把 s_pending 抄进 s_active
 *           -> on_slot() 每个槽比较 s_phase < s_active 决定输出高低。
 *
 * 两个变量分工是这一课的关键：
 *   s_pending = 任务想设的亮度（随时可改）
 *   s_active  = 本周期正在用的亮度（只在周期边界更新）
 * 分开存，改亮度就不会切出一个畸形脉冲。
 *
 * 分层版（BSP 拆成 components/BSP/SOFT_PWM）见 ../10-software-pwm/。
 */

#include <stdbool.h>
#include <stdint.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "driver/gpio.h"
#include "driver/gptimer.h"

/* ============================================================
 * ① 硬件与参数配置
 * ============================================================ */

#define PWM_GPIO GPIO_NUM_1        /* DNESP32S3 V1.2 板载红色 LED，低电平点亮 */
#define SOFT_PWM_SLOTS 20U         /* 一周期切 20 槽，每槽 = 5% 占空比 */
#define SLOT_US 500U               /* 每槽 500 us，20 槽 = 10 ms = 100 Hz */
#define GPTIMER_RESOLUTION_HZ 1000000 /* 1 MHz，即每计数一次 1 us，方便按微秒配报警 */
#define DEMO_STEP_DELAY_MS 1500    /* 演示用：每个档位停留 1.5 s */

static const char *TAG = "soft_pwm";

/* ============================================================
 * ② 槽状态机（运行在 GPTimer 的 ISR 上下文）
 * 一个周期内的三件事：周期开头换亮度、按槽比较输出电平、槽号回绕。
 * ============================================================ */

static gptimer_handle_t s_timer;
/* 双核 MCU 上，任务和 ISR 都可能访问下面三个变量，volatile 不够，要临界区。 */
static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;
static unsigned s_pending; /* 任务写入的「想设成多少槽」，在中断里被抄走 */
static unsigned s_active;  /* 本周期实际用于比较的槽数，只在周期边界更新 */
static unsigned s_phase;   /* 当前走到第几个槽，0..SOFT_PWM_SLOTS-1 */

static bool on_slot(gptimer_handle_t timer,
                    const gptimer_alarm_event_data_t *data,
                    void *arg)
{
    (void)timer;
    (void)data;
    (void)arg;

    /* 第 1 步：槽号回到 0，说明新周期开始，此刻才采用任务提交的新亮度。
     * 若在这里之外改 s_active，面板上就会出现一个半新半旧的畸形脉冲。 */
    if (s_phase == 0) {
        portENTER_CRITICAL_ISR(&s_lock);
        s_active = s_pending;
        portEXIT_CRITICAL_ISR(&s_lock);
    }

    /* 第 2 步：按槽号决定输出。低电平点亮，所以「亮的槽」写 0。 */
    gpio_set_level(PWM_GPIO, s_phase < s_active ? 0 : 1);

    /* 第 3 步：槽号前进并回绕，形成周期。 */
    s_phase = (s_phase + 1) % SOFT_PWM_SLOTS;

    return false; /* 没有唤醒任何任务，无需请求任务切换 */
}

/* ============================================================
 * ③ 提交亮度目标（运行在任务上下文）
 * ============================================================ */

/* slots_on = 0 全灭，= SOFT_PWM_SLOTS 全亮；新值在下一个周期边界生效。 */
static void soft_pwm_set(unsigned slots_on)
{
    /* 越界会让「槽号 < 槽数」的比较失去意义，直接忽略比钳位更好排查。 */
    if (slots_on > SOFT_PWM_SLOTS) {
        return;
    }

    /* ESP32-S3 是双核；只加 volatile 不能代替任务与 ISR 之间的互斥，
     * 必须进临界区，否则可能读到写了一半的值。 */
    portENTER_CRITICAL(&s_lock);
    s_pending = slots_on;
    portEXIT_CRITICAL(&s_lock);
}

/* ============================================================
 * ④ 初始化：先把引脚配好，再开定时器
 * ============================================================ */

static void soft_pwm_init(void)
{
    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << PWM_GPIO,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,    /* 外部电路已定型，不用内部上下拉 */
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,       /* 输出脚不需要中断 */
    };
    gpio_config(&config);
    /* 先熄灯再启动定时器：避免从复位到第一个报警之间亮着上一次残留的状态。 */
    gpio_set_level(PWM_GPIO, 1);

    gptimer_new_timer(&(gptimer_config_t){
        .clk_src = GPTIMER_CLK_SRC_DEFAULT,
        .direction = GPTIMER_COUNT_UP,
        .resolution_hz = GPTIMER_RESOLUTION_HZ,
    }, &s_timer);

    gptimer_register_event_callbacks(s_timer,
        &(gptimer_event_callbacks_t){.on_alarm = on_slot}, NULL);

    /* 报警值 = 槽长换算成的计数次数：500 us / 1 us = 500。
     * auto_reload 让定时器到点自动重装，于是每 500 us 报警一次，连续不断。 */
    gptimer_set_alarm_action(s_timer, &(gptimer_alarm_config_t){
        .alarm_count = SLOT_US,
        .flags.auto_reload_on_alarm = true,
    });

    gptimer_enable(s_timer);
    gptimer_start(s_timer);
}

/* ============================================================
 * ⑤ 入口：任务只选档位，波形交给中断
 * ============================================================ */

void app_main(void)
{
    soft_pwm_init();

    /* 0 槽全灭，20 槽全亮；中间四档按 5 槽一档取，便于肉眼区分。 */
    static const unsigned levels[] = {0, 5, 10, 15, 20};

    while (1) {
        for (unsigned i = 0; i < sizeof(levels) / sizeof(levels[0]); ++i) {
            soft_pwm_set(levels[i]);
            /* 槽数 × 5% = 点亮时间占比。 */
            ESP_LOGI(TAG, "logical brightness=%u%%", levels[i] * (100 / SOFT_PWM_SLOTS));

            /* 这里只控制「演示档位停留多久」，不是 PWM 周期。
             * 任务睡着的时候，on_slot() 仍每 500 us 换一次槽。 */
            vTaskDelay(pdMS_TO_TICKS(DEMO_STEP_DELAY_MS));
        }
    }
}
