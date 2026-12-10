/*
 * 09-01-event-state-machine-single-main —— 按键事件驱动的 LED 状态机（单文件版）
 *
 * 这一课里其实有两个状态机，单文件版把它们并排放在一起看：
 *   ③ 按键消抖状态机：把「电平抖动」收敛成「一次按下」这个事件；
 *   ④ 模式状态机：收到事件就转移，再由「进入时刻」推导 LED 此刻该亮还是灭。
 *
 * 数据通路：gpio_get_level() -> key_poll() 一次按下 -> 模式前进一步
 *           -> mode_led_on() 由 mode 与经过时间算输出 -> led_set()。
 *
 * 全部逻辑在 app_main() 所在的那个任务里跑，没有创建新任务、不用队列、
 * 也不用中断，所以不存在跨任务的共享变量保护问题。
 *
 * 分层版（BSP 拆成 components/BSP/KEY、components/BSP/LED）见 ../09-event-state-machine/。
 */

#include <stdbool.h>
#include <stdint.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "driver/gpio.h"

/* ============================================================
 * ① 硬件与参数配置
 * 板级差异、时间常数都收在这里，改参数只改这一段。
 * ============================================================ */

#define LED_GPIO GPIO_NUM_1   /* DNESP32S3 V1.2 板载红色 LED，低电平点亮 */
#define BOOT_KEY_GPIO GPIO_NUM_0 /* DNESP32S3 V1.2 的 BOOT 按键，按下接地 */

#define DEBOUNCE_US 20000     /* 消抖窗口：机械按键抖动一般 5~20 ms 内结束 */
#define BLINK_HALF_PERIOD_US 500000 /* 闪烁的半周期，500 ms 亮 + 500 ms 灭 */
#define POLL_PERIOD_MS 10     /* 主循环节拍，也是按键采样周期 */

static const char *TAG = "state";

/* ============================================================
 * ② LED 控制
 * 业务语义用 true=亮，硬件是低电平点亮，取反这一层只在这里做。
 * ============================================================ */

/* led_init() 里要先熄灭一次，所以先给出原型，免得调用时还没见到定义。 */
static void led_set(bool on);

static void led_init(void)
{
    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << LED_GPIO,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,    /* 外部电路已定型，不用内部上下拉 */
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,       /* 输出脚不需要中断 */
    };
    gpio_config(&config);
    led_set(false); /* 上电先熄灭，避免复位瞬间残留高亮 */
}

static void led_set(bool on)
{
    gpio_set_level(LED_GPIO, on ? 0 : 1);
}

/* ============================================================
 * ③ 按键消抖状态机
 * 四个状态量：原始电平 s_raw、稳定电平 s_stable、
 * 最后一次变化时刻 s_changed_at、是否允许报下一次按下 s_press_allowed。
 *
 * key_poll() 自己绝不延时，只靠传入的时间戳判断「稳定了多久」，
 * 所以调用它不会破坏主循环的 10 ms 节拍。
 * ============================================================ */

static int s_raw = 1;        /* 最近一次读到的原始电平 */
static int s_stable = 1;     /* 已确认稳定的电平 */
static int64_t s_changed_at; /* 原始电平最后一次变化的时刻 */
/* true 表示允许产生下一次按下事件：上电时松开、或按下结束后重新松开才置真。
 * 这个变量就是「按住 BOOT 只切换一次」的实现。 */
static bool s_press_allowed;

static void key_init(void)
{
    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << BOOT_KEY_GPIO,
        .mode = GPIO_MODE_INPUT,
        /* 原理图未画外部上拉；内部上拉让松开时的 GPIO0 稳定为高电平。 */
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE, /* 本篇是轮询，中断留给后续 EXIT 实验 */
    };
    gpio_config(&config);
    s_raw = s_stable = 1;
    s_changed_at = 0;
    /* 上电时正按住 BOOT 不当作一次新按下：要等松开稳定后才允许报事件。 */
    s_press_allowed = gpio_get_level(BOOT_KEY_GPIO) == 1;
}

/* 返回 true 表示「刚刚发生了一次稳定的按下」，每次按下只返回一次。 */
static bool key_poll(int64_t now_us)
{
    int raw = gpio_get_level(BOOT_KEY_GPIO);

    /* 第 1 步：电平刚变化，重新开始消抖计时。 */
    if (raw != s_raw) {
        s_raw = raw;
        s_changed_at = now_us;
    }

    /* 第 2 步：这个电平还没稳定满 DEBOUNCE_US，本轮不产生任何事件。 */
    if (now_us - s_changed_at < DEBOUNCE_US) {
        return false;
    }

    /* 第 3 步：读到稳定的高电平，说明键已松开，重新允许下一次按下。 */
    if (s_raw == 1) {
        s_press_allowed = true;
    }

    /* 第 4 步：稳定值和上次确认的一样，没有新事件。 */
    if (s_raw == s_stable) {
        return false;
    }

    /* 第 5 步：稳定值变了，记录新状态。 */
    s_stable = s_raw;

    /* 第 6 步：新状态是按下且当前允许报事件，就报一次并禁止连发。 */
    if (s_stable == 0 && s_press_allowed) {
        s_press_allowed = false;
        return true;
    }
    return false;
}

/* ============================================================
 * ④ 模式状态机
 * 三个状态首尾相接：OFF -> ON -> BLINK -> OFF。
 * 收到一次按下事件就前进一步；LED 输出不存变量，每次都由
 * 「当前 mode + 进入该 mode 的时刻」算出来，所以漏拍也不会漂移。
 * ============================================================ */

typedef enum {
    MODE_OFF,   /* 常灭 */
    MODE_ON,    /* 常亮 */
    MODE_BLINK, /* 按半周期闪烁 */
    MODE_COUNT, /* 只用来做取模，不是真实状态 */
} mode_t;

static mode_t mode_next(mode_t mode)
{
    return (mode_t)((mode + 1) % MODE_COUNT);
}

/* 由当前模式与「进入该模式的时刻」推导 LED 此刻应该亮还是灭。 */
static bool mode_led_on(mode_t mode, int64_t entered_at, int64_t now_us)
{
    switch (mode) {
    case MODE_ON:
        return true;
    case MODE_BLINK: {
        /* 不靠计数器累加，而是用经过时间除以半周期取商，再按奇偶决定亮灭。
         * 好处是即使某一拍被调度器推迟，相位依然跟着真实时间走。 */
        int64_t elapsed = now_us - entered_at;
        int64_t half_periods = elapsed / BLINK_HALF_PERIOD_US;
        return (half_periods % 2 == 0);
    }
    case MODE_OFF:
    default:
        return false;
    }
}

/* ============================================================
 * ⑤ 入口：主循环把两个状态机串起来
 * ============================================================ */

void app_main(void)
{
    led_init();
    key_init();

    mode_t mode = MODE_OFF;
    int64_t entered_at = esp_timer_get_time(); /* 进入当前模式的时刻 */
    bool previous_on = false;                  /* 上一次已写入 LED 的输出，用于边沿触发 */

    TickType_t wake = xTaskGetTickCount();
    while (1) {
        int64_t now = esp_timer_get_time();

        /* 按键事件触发状态转移；按住不放不会连续切换。 */
        if (key_poll(now)) {
            mode = mode_next(mode);
            entered_at = now;
            ESP_LOGI(TAG, "mode=%d (0=OFF, 1=ON, 2=BLINK)", (int)mode);
        }

        /* 只有输出真的变了才写 GPIO：3 个模式里多数节拍输出是不变的。 */
        bool on = mode_led_on(mode, entered_at, now);
        if (on != previous_on) {
            led_set(on);
            previous_on = on;
        }

        /* 用 vTaskDelayUntil 而不是 vTaskDelay：按绝对时刻排下一拍，
         * 这样本轮略慢于 10 ms 也不会把误差累积下去。 */
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(POLL_PERIOD_MS));
    }
}
