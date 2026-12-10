/*
 * 第 07 课的单文件版本：GPTimer 硬件报警 + 任务通知。
 *
 * 数据通路：GPTimer 计数到 1000000 → 硬件报警(ISR) → on_alarm() 发任务通知
 *           → app_main 循环被唤醒 → 翻转 LED 并打印实际间隔。
 *
 * 与 BSP 分层版（../07-gptimer-periodic-led/）逻辑完全相同，
 * 区别只在于分层：分层版的 LED 在 components/BSP/LED/、
 * 定时器在 components/BSP/TICK/，这里为了「一屏读完」内联到 main.c。
 *
 * 阅读顺序：① 配置 → ② LED → ③ 报警回调 → ④ 启动定时器 → ⑤ 入口
 */
#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>

#include "driver/gpio.h"
#include "driver/gptimer.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "gptimer";

/* ==================== ① 硬件与参数配置 ==================== */

#define LED_GPIO GPIO_NUM_1 /* DNESP32S3 V1.2 板载红色 LED，低电平点亮 */

/* 计数器分辨率：1 MHz，即每计数一次 1 us。 */
#define TICK_RESOLUTION_HZ 1000000
/* 计数从 0 增到 1000000 时报警：(1000000 - 0) / 1000000 Hz = 1 s。 */
#define TICK_ALARM_COUNT 1000000

/* ==================== ② LED（原 BSP/LED/led.c） ==================== */

static void led_set(bool on)
{
    /* 业务语义 true = 亮；硬件是低电平点亮，故取反。 */
    gpio_set_level(LED_GPIO, on ? 0 : 1);
}

static void led_init(void)
{
    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << LED_GPIO,
        .mode = GPIO_MODE_OUTPUT,
        /* 外部电路已定型，不用内部上下拉。 */
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        /* 输出脚不用中断。 */
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&config);
    led_set(false);
}

/* ==================== ③ 报警回调（原 BSP/TICK/tick.c） ==================== */

static gptimer_handle_t s_timer;

/* 回调运行在 ISR 上下文：只发任务通知，不碰 GPIO、不打日志、不阻塞。 */
static bool on_alarm(gptimer_handle_t timer,
                     const gptimer_alarm_event_data_t *event, void *arg)
{
    (void)timer;
    (void)event;

    BaseType_t woken = pdFALSE;
    /* arg 是注册回调时传入的任务句柄；ISR 里只能用 FromISR 版本。 */
    vTaskNotifyGiveFromISR((TaskHandle_t)arg, &woken);
    /* 驱动按返回值决定是否请求任务切换，无需再 portYIELD_FROM_ISR。 */
    return woken == pdTRUE;
}

/* ==================== ④ 启动定时器 ==================== */

static void tick_start(TaskHandle_t receiver)
{
    /* 1. 创建定时器：1 MHz 计数，每计一次 1 us，向上计数。 */
    gptimer_new_timer(&(gptimer_config_t){
        .clk_src = GPTIMER_CLK_SRC_DEFAULT,
        .direction = GPTIMER_COUNT_UP,
        .resolution_hz = TICK_RESOLUTION_HZ,
    }, &s_timer);

    /* 2. 注册报警回调；receiver 会原样作为回调的 arg 传回。
          注册必须在 gptimer_enable() 之前完成。 */
    gptimer_register_event_callbacks(s_timer,
        &(gptimer_event_callbacks_t){.on_alarm = on_alarm}, receiver);

    /* 3. 计数 0 → 1000000 时报警；报警后硬件自动重载为 0，开始下一轮。 */
    gptimer_set_alarm_action(s_timer, &(gptimer_alarm_config_t){
        .reload_count = 0,
        .alarm_count = TICK_ALARM_COUNT,
        .flags.auto_reload_on_alarm = true,
    });

    /* 4. 使能（含中断服务）并启动，硬件从此开始计数。 */
    gptimer_enable(s_timer);
    gptimer_start(s_timer);
}

/* ==================== ⑤ 入口 ==================== */

void app_main(void)
{
    led_init();

    /* app_main 跑在 main_task 里；把它的句柄交给定时器当通知的收件人。
       该任务在整个定时器运行期间一直存在，句柄保持有效。 */
    TaskHandle_t receiver = xTaskGetCurrentTaskHandle();
    tick_start(receiver);

    bool on = false;
    int64_t previous = esp_timer_get_time(); /* 单调微秒时间，用于量间隔 */
    while (1) {
        /* 没有通知时阻塞让出 CPU；pdTRUE 表示读取后清零，
           返回值是这段时间累计的报警次数。 */
        uint32_t count = ulTaskNotifyTake(pdTRUE, portMAX_DELAY);

        /* 奇数次报警才翻转，偶数次相互抵消：
           任务暂时没空时，积压的次数也不会破坏亮灭的最终状态。 */
        if (count & 1U) {
            on = !on;
        }
        led_set(on);

        /* alarms 持续为 1 说明没有积压；task interval 应接近 1000000 us。 */
        int64_t now = esp_timer_get_time();
        ESP_LOGI(TAG, "alarms=%" PRIu32 ", task interval=%" PRId64
                 " us, LED=%d", count, now - previous, on);
        previous = now;
    }
}
