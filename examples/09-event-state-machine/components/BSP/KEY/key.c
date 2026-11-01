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
static bool s_armed;

void key_init(void)
{
    gpio_config(&(gpio_config_t){
        .pin_bit_mask = 1ULL << BOOT_KEY_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    });
    s_raw = s_stable = 1;
    s_changed_at = 0;
    /* 上电按住 BOOT 时不视为新按下，松开稳定后才允许产生事件。 */
    s_armed = gpio_get_level(BOOT_KEY_GPIO) == 1;
}

bool key_poll(int64_t now_us)
{
    int raw = gpio_get_level(BOOT_KEY_GPIO);
    if (raw != s_raw) {
        s_raw = raw;
        s_changed_at = now_us; /* 发生任意抖动，都重新计时 */
    }
    if (now_us - s_changed_at < DEBOUNCE_US) return false;
    if (s_raw == 1) s_armed = true;
    if (s_raw == s_stable) return false;
    s_stable = s_raw;
    if (s_stable == 0 && s_armed) {
        s_armed = false;
        return true;
    }
    return false;
}
