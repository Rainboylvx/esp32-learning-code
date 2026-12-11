/*
 * 11-02-ledc-hardware-fade-single-main —— LEDC 硬件渐变呼吸灯（单文件版）
 *
 * 与 11-01（面包板外接 LED）不同，这一课的渐变是**硬件执行**的：
 * 任务只调一次 ledc_set_fade_with_time()，LEDC 自己把占空比从 A 走到 B，
 * 走完在中断里回调 fade_done()，回调只给任务发一次通知。
 * 所以渐变期间任务完全空着，可以照常每 10 ms 扫 BOOT 键。
 *
 * 数据通路：任务 fade_to() -> LEDC 硬件渐变 -> fade_done()(ISR) 发通知
 *           -> 任务 ulTaskNotifyTake() 醒来，决定下一段往哪儿渐。
 *
 * 分层版（BSP 拆成 components/BSP/PWM_LED、KEY）见 ../11-ledc-hardware-fade/。
 */

#include <stdbool.h>
#include <stdint.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "driver/gpio.h"
#include "driver/ledc.h"

/* ============================================================
 * ① 硬件与参数配置
 * ============================================================ */

#define LED_GPIO GPIO_NUM_1 /* DNESP32S3 V1.2 板载红色 LED */
#define BOOT_KEY_GPIO GPIO_NUM_0

#define LEDC_FREQ_HZ 5000        /* 5 kHz：高于人眼感知，也不会让分频器溢出 */
#define LEDC_DUTY_MAX 1023       /* 10 bit 分辨率，0..1023 */
#define LEDC_TIMER LEDC_TIMER_0
#define LEDC_CHANNEL LEDC_CHANNEL_0
#define LEDC_MODE LEDC_LOW_SPEED_MODE

#define FADE_MS 1000       /* 每一段渐变时长：约 1 秒渐亮、1 秒渐暗 */
#define POLL_MS 10         /* 按键扫描节拍 */
#define DEBOUNCE_US 20000  /* 按键消抖窗口 */

static const char *TAG = "fade";

/* ============================================================
 * ② PWM 输出：只负责“现在亮多少”，不涉及渐变
 * ============================================================ */

static void pwm_led_init(void)
{
    const ledc_timer_config_t timer = {
        .speed_mode = LEDC_MODE,
        .duty_resolution = LEDC_TIMER_10_BIT,
        .timer_num = LEDC_TIMER,
        .freq_hz = LEDC_FREQ_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ledc_timer_config(&timer);

    const ledc_channel_config_t channel = {
        .gpio_num = LED_GPIO,
        .speed_mode = LEDC_MODE,
        .channel = LEDC_CHANNEL,
        .intr_type = LEDC_INTR_DISABLE,
        .timer_sel = LEDC_TIMER,
        .duty = 0,
        .hpoint = 0,
        /* 板载 LED 是低电平点亮，硬件反相后“duty 越大越亮”，
         * 于是 0 = 熄灭、1023 = 最亮，和业务语义一致。 */
        .flags.output_invert = 1,
    };
    ledc_channel_config(&channel);
}

static void pwm_led_set(uint32_t brightness)
{
    ledc_set_duty(LEDC_MODE, LEDC_CHANNEL, brightness);
    ledc_update_duty(LEDC_MODE, LEDC_CHANNEL);
}

/* ============================================================
 * ③ 硬件渐变：发起、完成回调、中止
 * ============================================================ */

static bool IRAM_ATTR fade_done(const ledc_cb_param_t *event, void *arg)
{
    (void)event;
    BaseType_t woken = pdFALSE;
    /* 回调在 ISR 里，能做的只有通知任务；下一段渐变由任务决定。 */
    vTaskNotifyGiveFromISR((TaskHandle_t)arg, &woken);
    return woken == pdTRUE; /* 告诉调度器是否需要切任务 */
}

static void fade_init(TaskHandle_t receiver)
{
    /* 渐变服务不是默认打开的，要先 install；0 表示不挂中断优先级参数。 */
    ledc_fade_func_install(0);
    ledc_cb_register(LEDC_MODE, LEDC_CHANNEL,
                     &(ledc_cbs_t){.fade_cb = fade_done}, receiver);
}

/* 发起一段渐变：从当前亮度线性走到 brightness，耗时 duration_ms。
 * NO_WAIT 表示立刻返回，不阻塞任务。 */
static void fade_to(uint32_t brightness, int duration_ms)
{
    ledc_set_fade_with_time(LEDC_MODE, LEDC_CHANNEL, brightness, duration_ms);
    ledc_fade_start(LEDC_MODE, LEDC_CHANNEL, LEDC_FADE_NO_WAIT);
}

static void fade_stop(void)
{
    /* 只有停下来的通道才允许改 duty，否则新设置会和正在跑的渐变打架。 */
    ledc_fade_stop(LEDC_MODE, LEDC_CHANNEL);
}

/* ============================================================
 * ④ 按键消抖：与 09-01 的 key_poll() 完全相同，这里只保留最简注释
 * 四个状态量：原始值、稳定值、变化时刻、是否允许报下一次按下。
 * ============================================================ */

static int s_raw = 1, s_stable = 1;
static int64_t s_changed_at;
static bool s_press_allowed;

static void key_init(void)
{
    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << BOOT_KEY_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE, /* 原理图无外部上拉，靠内部上拉保持高电平 */
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&config);
    s_raw = s_stable = 1;
    s_changed_at = 0;
    s_press_allowed = gpio_get_level(BOOT_KEY_GPIO) == 1; /* 上电正按住不算一次按下 */
}

static bool key_poll(int64_t now_us)
{
    int raw = gpio_get_level(BOOT_KEY_GPIO);

    if (raw != s_raw) { /* 1. 电平刚变，重新计时 */
        s_raw = raw;
        s_changed_at = now_us;
    }
    if (now_us - s_changed_at < DEBOUNCE_US) { /* 2. 抖动期，不报事件 */
        return false;
    }
    if (s_raw == 1) { /* 3. 稳定松开，重新允许下一次按下 */
        s_press_allowed = true;
    }
    if (s_raw == s_stable) { /* 4. 与上次确认的一致，没有新事件 */
        return false;
    }
    s_stable = s_raw; /* 5. 记录新的稳定值 */
    if (s_stable == 0 && s_press_allowed) { /* 6. 报一次，并禁止连发 */
        s_press_allowed = false;
        return true;
    }
    return false;
}

/* ============================================================
 * ⑤ 入口：任务只做决策，波形交给硬件
 * ============================================================ */

void app_main(void)
{
    pwm_led_init();
    key_init();
    fade_init(xTaskGetCurrentTaskHandle()); /* 完成通知投递给本任务 */

    bool running = true;
    uint32_t target = LEDC_DUTY_MAX;
    fade_to(target, FADE_MS);

    TickType_t wake = xTaskGetTickCount();
    while (1) {
        if (key_poll(esp_timer_get_time())) {
            /* 先中止渐变，再清掉可能已排队的完成通知，
             * 否则一恢复就会收到一条“上一段已完成”，误启下一段。 */
            fade_stop();
            ulTaskNotifyTake(pdTRUE, 0);
            running = !running;
            if (running) {
                /* 从暗端重来：暂停若停在终点，直接 fade_to 会成为零距离渐变。 */
                pwm_led_set(0);
                target = LEDC_DUTY_MAX;
                fade_to(target, FADE_MS);
            }
            ESP_LOGI(TAG, "%s", running ? "restart from dark" : "paused");
        } else if (ulTaskNotifyTake(pdTRUE, 0) && running) {
            /* 收到完成通知：这一段走完了，把方向反过来。 */
            target = (target == LEDC_DUTY_MAX) ? 0 : LEDC_DUTY_MAX;
            fade_to(target, FADE_MS);
            ESP_LOGI(TAG, "next segment -> %u", (unsigned)target);
        }
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(POLL_MS));
    }
}
