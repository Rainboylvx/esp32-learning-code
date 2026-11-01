/*
 * KEY BSP：BOOT 键的轮询式消抖。
 *
 * 由唯一任务每 10 ms 调用 key_poll()，内部不延时，只靠时间戳判断稳定。
 */
#include "key.h"

#include "driver/gpio.h"

#define BOOT_KEY_GPIO GPIO_NUM_0 /* DNESP32S3 V1.2：BOOT 按键按下接地 */
#define DEBOUNCE_US 20000        /* 机械按键抖动一般在 5~20 ms 内结束 */

/* 原始值、稳定值和变化时间均由扫描任务独占。 */
static int s_raw = 1, s_stable = 1;
static int64_t s_changed_at;
/* true 表示允许产生下一次按下事件：上电时松开、或按下结束后重新松开才置真。 */
static bool s_press_allowed;

void key_init(void)
{
    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << BOOT_KEY_GPIO,
        .mode = GPIO_MODE_INPUT,
        // 原理图未画外部上拉；内部上拉让松开时的 GPIO0 稳定为高电平。
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        // 本篇使用轮询，中断留到后续 EXIT 实验。
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&config);
    s_raw = s_stable = 1;
    s_changed_at = 0;
    /* 上电按住 BOOT 时不视为新按下，松开稳定后才允许产生事件。 */
    s_press_allowed = gpio_get_level(BOOT_KEY_GPIO) == 1;
}

bool key_poll(int64_t now_us)
{
    int raw = gpio_get_level(BOOT_KEY_GPIO);

    /* 第 1 步：电平刚变化，重新开始 20 ms 计时。 */
    if (raw != s_raw) {
        s_raw = raw;
        s_changed_at = now_us;
    }

    /* 第 2 步：这个电平还没稳定满 20 ms，本轮不产生事件。 */
    if (now_us - s_changed_at < DEBOUNCE_US) return false;

    /* 第 3 步：读到稳定的高电平，说明键已松开，重新允许下一次按下。 */
    if (s_raw == 1) s_press_allowed = true;

    /* 第 4 步：稳定值和上次确认的一样，没有新事件。 */
    if (s_raw == s_stable) return false;

    /* 第 5 步：稳定值变了，记录新状态。 */
    s_stable = s_raw;

    /* 第 6 步：新状态是按下，且当前允许报事件，就报一次并禁止连发。 */
    if (s_stable == 0 && s_press_allowed) {
        s_press_allowed = false;
        return true;
    }
    return false;
}
