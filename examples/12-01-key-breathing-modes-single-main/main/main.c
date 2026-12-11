/*
 * 12-01-key-breathing-modes-single-main —— 按键切换呼吸灯模式（单文件版）
 *
 * 这一课是第 05～11 课的组合：BOOT 产生事件、队列传递事件、
 * 状态机决定“熄灭 / 常亮 / 呼吸”、LEDC 持续输出 PWM。
 *
 * 两个生产者，一个消费者：
 *   按键任务（10 ms 扫描）    -> 队列，portMAX_DELAY：模式切换一次都不能丢
 *   esp_timer 周期回调（20 ms）-> 队列，等待 0        ：刷新机会可以合并
 *   主任务                     -> 出队、改状态、写 PWM
 *
 * 只有主任务改状态和 PWM，所以不需要锁。
 *
 * 分层版（BSP + main/app_model.c + tests/）见 ../12-key-breathing-modes/。
 */

#include <stdbool.h>
#include <stdint.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include "driver/gpio.h"
#include "driver/ledc.h"

/* ============================================================
 * ① 硬件与参数配置
 * ============================================================ */

#define LED_GPIO GPIO_NUM_1 /* DNESP32S3 V1.2 板载红色 LED，低电平点亮 */
#define BOOT_KEY_GPIO GPIO_NUM_0

#define LEDC_FREQ_HZ 5000
#define LEDC_DUTY_MAX 1023
#define LEDC_TIMER LEDC_TIMER_0
#define LEDC_CHANNEL LEDC_CHANNEL_0
#define LEDC_MODE LEDC_LOW_SPEED_MODE

#define KEY_POLL_MS 10        /* 按键扫描节拍 */
#define REFRESH_MS 20         /* 亮度刷新节拍：50 Hz，够用且不浪费 CPU */
#define DEBOUNCE_US 20000     /* 按键消抖窗口 */
#define BREATH_PERIOD_US 2000000 /* 一个完整呼吸 2 秒：1 秒渐亮 + 1 秒渐暗 */

static const char *TAG = "modes";

/* ============================================================
 * ② PWM 输出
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
        /* 板载 LED 低电平点亮：硬件反相后 brightness 越大越亮。 */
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
 * ③ 状态机：三个模式 + 按“进入时刻”算亮度
 * 这里是纯计算，不碰 GPIO / LEDC / FreeRTOS / esp_timer。
 * ============================================================ */

typedef enum {
    APP_OFF,    /* 常灭 */
    APP_ON,     /* 常亮 */
    APP_BREATH, /* 呼吸 */
} app_mode_t;

typedef struct {
    app_mode_t mode;
    int64_t entered_at_us; /* 进入当前模式的时刻，呼吸相位从这里算 */
} app_model_t;

static void app_model_next(app_model_t *model, int64_t now_us)
{
    model->mode = (app_mode_t)((model->mode + 1) % 3);
    model->entered_at_us = now_us;
}

static uint32_t app_model_brightness(const app_model_t *model, int64_t now_us)
{
    if (model->mode == APP_OFF) {
        return 0;
    }
    if (model->mode == APP_ON) {
        return LEDC_DUTY_MAX;
    }

    /* 一个呼吸周期内先涨后落：把相位折叠成 0..1s 的“斜坡值”。 */
    int64_t phase = (now_us - model->entered_at_us) % BREATH_PERIOD_US;
    int64_t ramp = (phase <= BREATH_PERIOD_US / 2) ? phase : BREATH_PERIOD_US - phase;

    /* 平方曲线：暗部变化慢、亮部变化快，暗处层次比线性更好看。
     * ramp 最大 1e6，ramp*ramp*1023 最大约 1.02e15，仍在 int64_t 内。 */
    return (uint32_t)(ramp * ramp * LEDC_DUTY_MAX / 1000000000000LL);
}

/* ============================================================
 * ④ 事件：类型、队列、两个生产者
 * ============================================================ */

typedef enum {
    EVENT_TICK, /* 定时刷新，可以丢 */
    EVENT_KEY,  /* 按键，不能丢 */
} event_t;

static QueueHandle_t s_events;

/* key_poll() 的定义在下一段，这里先用原型声明，免得生产者看不到它。 */
static bool key_poll(int64_t now_us);

/* 生产者 1：esp_timer 周期回调，运行在 esp_timer 任务里。
 * 等待 0：队列满就放弃这一次刷新——亮度按绝对时间算，下一拍会自己追上。 */
static void tick_callback(void *arg)
{
    (void)arg;
    event_t event = EVENT_TICK;
    xQueueSend(s_events, &event, 0);
}

/* 生产者 2：按键任务，允许阻塞等待，保证每次按下都被保留。 */
static void key_task(void *arg)
{
    (void)arg;
    TickType_t wake = xTaskGetTickCount();
    while (1) {
        if (key_poll(esp_timer_get_time())) {
            event_t event = EVENT_KEY;
            xQueueSend(s_events, &event, portMAX_DELAY);
        }
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(KEY_POLL_MS));
    }
}

/* ============================================================
 * ⑤ 按键消抖：与 09-01 的 key_poll() 相同，注释从简
 * ============================================================ */

static int s_raw = 1, s_stable = 1;
static int64_t s_changed_at;
static bool s_press_allowed;

static void key_init(void)
{
    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << BOOT_KEY_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE, /* 原理图无外部上拉 */
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&config);
    s_raw = s_stable = 1;
    s_changed_at = 0;
    s_press_allowed = gpio_get_level(BOOT_KEY_GPIO) == 1;
}

static bool key_poll(int64_t now_us) /* 返回 true = 刚发生一次稳定按下 */
{
    int raw = gpio_get_level(BOOT_KEY_GPIO);
    if (raw != s_raw) {
        s_raw = raw;
        s_changed_at = now_us;
    }
    if (now_us - s_changed_at < DEBOUNCE_US) {
        return false;
    }
    if (s_raw == 1) {
        s_press_allowed = true;
    }
    if (s_raw == s_stable) {
        return false;
    }
    s_stable = s_raw;
    if (s_stable == 0 && s_press_allowed) {
        s_press_allowed = false;
        return true;
    }
    return false;
}

/* ============================================================
 * ⑥ 入口
 * ============================================================ */

void app_main(void)
{
    pwm_led_init();
    key_init();

    s_events = xQueueCreate(16, sizeof(event_t));
    xTaskCreate(key_task, "key_input", 3072, NULL, 5, NULL);

    esp_timer_handle_t refresh;
    esp_timer_create(&(esp_timer_create_args_t){
        .callback = tick_callback,
        .dispatch_method = ESP_TIMER_TASK, /* 在 esp_timer 任务上下文里发队列，可用普通 API */
        .name = "refresh",
    }, &refresh);
    esp_timer_start_periodic(refresh, REFRESH_MS * 1000);

    app_model_t model = {.mode = APP_OFF, .entered_at_us = esp_timer_get_time()};
    uint32_t last = 0;

    while (1) {
        event_t event;
        /* 阻塞等事件：主任务没有事的时候完全不占 CPU。 */
        xQueueReceive(s_events, &event, portMAX_DELAY);
        int64_t now = esp_timer_get_time();

        if (event == EVENT_KEY) {
            app_model_next(&model, now);
            ESP_LOGI(TAG, "mode=%d (0=OFF, 1=ON, 2=BREATH)", (int)model.mode);
        }

        /* 无论哪种事件，都按“当前时刻”重算一次亮度，只在真的变了才写 PWM。 */
        uint32_t brightness = app_model_brightness(&model, now);
        if (brightness != last) {
            pwm_led_set(brightness);
            last = brightness;
        }
    }
}
