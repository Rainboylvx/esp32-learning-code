/*
 * 第 06 课的单文件版本：esp_timer 周期回调 + 任务通知。
 *
 * 数据通路：esp_timer 回调（公共高优先级 timer 任务）→ 任务通知
 *           → led_task() 翻转 LED 并打印实际间隔。
 *
 * 与 BSP 分层版（../06-esp-timer-periodic-led/）逻辑完全相同，
 * 区别只在于 LED 的 GPIO 细节：分层版在 components/BSP/LED/ 下，
 * 这里为了「一屏读完」内联到 main.c。
 *
 * 阅读顺序：① 配置 → ② LED → ③ 定时器回调 → ④ 任务 → ⑤ 入口
 */
#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>

#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "esp_timer_demo";

/* ==================== ① 硬件与参数配置 ==================== */

#define LED_GPIO GPIO_NUM_1      /* DNESP32S3 V1.2 板载红色 LED，低电平点亮 */
#define LED_PERIOD_US 1000000ULL /* 周期回调间隔：1,000,000 us = 1 秒 */

#define TASK_STACK_SIZE 3072 /* ESP-IDF 中 xTaskCreate() 的单位是字节 */
#define TASK_PRIORITY 5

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

/* ==================== ③ 定时器回调 ==================== */

static esp_timer_handle_t s_periodic_timer;

/* 默认 ESP_TIMER_TASK 模式下，所有 esp_timer 回调都在同一个
   高优先级任务里串行执行：这里只能做一次轻量通知，不能阻塞或打日志。 */
static void periodic_timer_callback(void *arg)
{
    /* 任务句柄通过创建定时器时的 arg 传入，避免回调里读可变的全局句柄。 */
    xTaskNotifyGive((TaskHandle_t)arg);
}

/* ==================== ④ LED 任务 ==================== */

static void led_task(void *arg)
{
    (void)arg;
    bool led_on = false;
    uint32_t total_expirations = 0;
    int64_t previous_time_us = esp_timer_get_time();

    while (1) {
        /* pdTRUE：读取后清零通知计数；没通知就阻塞，不占用 CPU。 */
        const uint32_t expirations = ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        const int64_t now_us = esp_timer_get_time();
        const int64_t elapsed_us = now_us - previous_time_us;
        previous_time_us = now_us;

        /* 任务来不及运行时，多次通知会合并成大于 1 的计数；
           逐次翻转才能保住亮灭奇偶性。 */
        for (uint32_t i = 0; i < expirations; ++i) {
            led_on = !led_on;
        }

        total_expirations += expirations;
        led_set(led_on);

        ESP_LOGI(TAG,
                 "handled=%" PRIu32 ", total=%" PRIu32
                 ", elapsed=%" PRId64 " us, LED %s",
                 expirations,
                 total_expirations,
                 elapsed_us,
                 led_on ? "on" : "off");
    }
}

/* ==================== ⑤ 入口 ==================== */

void app_main(void)
{
    TaskHandle_t led_task_handle = NULL;

    /* 1. 先初始化硬件并创建接收任务，回调参数才能拿到有效句柄。 */
    led_init();
    xTaskCreate(led_task, "led_task", TASK_STACK_SIZE, NULL, TASK_PRIORITY,
                &led_task_handle);

    /* 2. 配置并创建周期定时器（显式指定 ESP_TIMER_TASK 派发方式）。 */
    const esp_timer_create_args_t timer_args = {
        .callback = periodic_timer_callback,
        .arg = led_task_handle,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "periodic_led",
    };
    esp_timer_create(&timer_args, &s_periodic_timer);

    /* 3. 启动周期定时；单位是微秒。 */
    esp_timer_start_periodic(s_periodic_timer, LED_PERIOD_US);

    ESP_LOGI(TAG, "Started periodic timer: period=%" PRIu64 " us", LED_PERIOD_US);

    /* app_main 返回后由 IDF 删除；esp_timer 和 led_task 继续运行。 */
}
