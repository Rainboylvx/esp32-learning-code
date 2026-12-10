/*
 * 11-01-breadboard-breathing-single-main —— 面包板上的呼吸灯（单文件版）
 *
 * 硬件接线（DNESP32S3 V1.2 右下角 2×9 座子）：
 *   丝印 3V3  ──> 面包板正极轨
 *   丝印 GND  ──> 面包板负极轨
 *   丝印 D0   ──> 330Ω ──> LED 长脚(阳极)；LED 短脚(阴极) ──> 负极轨
 *   丝印 D0 就是 GPIO4。
 *
 * 亮度由 LEDC 硬件 PWM 输出，CPU 只在改亮度时写一次寄存器；
 * 这里用一个直白的 for 循环逐步改占空比，让人看得见“呼吸”的每一拍。
 */

#include <stdint.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "driver/ledc.h"

/* ============================================================
 * ① 硬件与参数配置
 * 想调呼吸的快慢、平滑度，只改这一段。
 * ============================================================ */

#define LED_GPIO GPIO_NUM_4 /* 丝印 D0：外接 LED 用，高电平点亮 */

#define LEDC_FREQ_HZ 1000           /* PWM 频率 1 kHz：远高于人眼，看不到闪烁 */
#define LEDC_DUTY_MAX 1023          /* 10 bit 分辨率：占空比范围 0..1023 */
#define LEDC_TIMER LEDC_TIMER_0     /* 用定时器 0 产生 1 kHz 的节拍 */
#define LEDC_CHANNEL LEDC_CHANNEL_0 /* 用通道 0 输出到 GPIO4 */
#define LEDC_MODE LEDC_LOW_SPEED_MODE

#define DUTY_STEP 4        /* 每次改多少占空比：4 / 1024 ≈ 0.4%，肉眼无台阶 */
#define STEP_DELAY_MS 5    /* 每步等 5 ms：256 步 ≈ 1.3 s，半个呼吸 */

static const char *TAG = "breathe";

/* ============================================================
 * ② 写亮度：全局唯一的“设成多少亮”出口
 * ============================================================ */

/* duty = 0 全灭，duty = LEDC_DUTY_MAX 最亮。 */
static void led_set_duty(uint32_t duty)
{
    /* 先把新值写进影子寄存器，再 update 才真正生效。
     * 分两步是有意的：多个通道可以一起 update，避免波形错位。 */
    ledc_set_duty(LEDC_MODE, LEDC_CHANNEL, duty);
    ledc_update_duty(LEDC_MODE, LEDC_CHANNEL);
}

/* ============================================================
 * ③ 初始化：LEDC 固定三步 —— 定时器、通道、占空比
 * ============================================================ */

static void led_init(void)
{
    /* 第 1 步：定时器只负责“多久一个周期”，不管引脚。 */
    const ledc_timer_config_t timer = {
        .speed_mode = LEDC_MODE,
        .duty_resolution = LEDC_TIMER_10_BIT, /* 分辨率 10 bit -> 0..1023 */
        .timer_num = LEDC_TIMER,
        .freq_hz = LEDC_FREQ_HZ,
        .clk_cfg = LEDC_AUTO_CLK, /* 让驱动自己挑时钟源并算分频 */
    };
    ledc_timer_config(&timer);

    /* 第 2 步：通道把“定时器 + 占空比”绑到具体引脚上。 */
    const ledc_channel_config_t channel = {
        .gpio_num = LED_GPIO,
        .speed_mode = LEDC_MODE,
        .channel = LEDC_CHANNEL,
        .intr_type = LEDC_INTR_DISABLE, /* 本课不需要占空比变化中断 */
        .timer_sel = LEDC_TIMER,
        .duty = 0,   /* 上电先灭，避免复位瞬间亮着 */
        .hpoint = 0, /* 相位偏移，0 表示每个周期从头开始点亮 */
    };
    ledc_channel_config(&channel);
}

/* ============================================================
 * ④ 一次完整呼吸：先渐亮，再渐暗
 * ============================================================ */

static void breathe_once(void)
{
    /* 上半程：0 -> 1023，越来越亮。 */
    int64_t started = esp_timer_get_time();
    for (uint32_t duty = 0; duty <= LEDC_DUTY_MAX; duty += DUTY_STEP) {
        led_set_duty(duty);
        vTaskDelay(pdMS_TO_TICKS(STEP_DELAY_MS));
    }
    led_set_duty(LEDC_DUTY_MAX); /* 循环末值可能没走到 1023，补一次 */
    ESP_LOGI(TAG, "fade up: %lld ms", (esp_timer_get_time() - started) / 1000);

    /* 下半程：1023 -> 0，越来越暗。 */
    started = esp_timer_get_time();
    for (int32_t duty = LEDC_DUTY_MAX; duty >= 0; duty -= DUTY_STEP) {
        led_set_duty((uint32_t)duty);
        vTaskDelay(pdMS_TO_TICKS(STEP_DELAY_MS));
    }
    led_set_duty(0);
    ESP_LOGI(TAG, "fade down: %lld ms", (esp_timer_get_time() - started) / 1000);
}

/* ============================================================
 * ⑤ 入口
 * ============================================================ */

void app_main(void)
{
    led_init();

    /* 只有一个任务、没有别的事要做，所以这里用最直白的阻塞循环。
     * 想看“接线通不通”，把下面这行换成 led_set_duty(512); 让它半亮常开。 */
    while (1) {
        breathe_once();
    }
}
