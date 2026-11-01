/*
 * 06-esp-timer-periodic-led —— ESP Timer 周期任务通知
 *
 * 数据通路：esp_timer 回调(高优先级 timer 任务) -> 任务通知
 *           -> led_task() 翻转 LED 并打印实际间隔。
 *
 * 回调里不碰 GPIO、不打日志、不阻塞，实际工作全交给普通优先级任务。
 */
#include <inttypes.h>
#include <stdbool.h>
#include <stdint.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "led.h"

static const char *TAG = "esp_timer_demo";

static esp_timer_handle_t s_periodic_timer;

/* 默认 ESP_TIMER_TASK 模式下所有回调都在同一个高优先级任务里串行执行。 */
static void periodic_timer_callback(void *arg)
{
    xTaskNotifyGive((TaskHandle_t)arg);
}

static void led_task(void *arg)
{
    (void)arg;
    bool led_on = false;
    uint32_t total_expirations = 0;
    int64_t previous_time_us = esp_timer_get_time();

    while (1) {
        /* pdTRUE：读取后清零通知计数，不占用 CPU 轮询。 */
        const uint32_t expirations = ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        const int64_t now_us = esp_timer_get_time();
        const int64_t elapsed_us = now_us - previous_time_us;
        previous_time_us = now_us;

        /* 任务来不及运行时多次通知会合并成 >1 的计数，逐次翻转才能保住奇偶。 */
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

void app_main(void)
{
    TaskHandle_t led_task_handle = NULL;

    led_init();

    /* 必须先有任务，回调参数才能拿到有效句柄。 */
    xTaskCreate(led_task, "led_task", 3072, NULL, 5, &led_task_handle);

    const esp_timer_create_args_t timer_args = {
        .callback = periodic_timer_callback,
        .arg = led_task_handle,
        .dispatch_method = ESP_TIMER_TASK,
        .name = "periodic_led",
    };

    esp_timer_create(&timer_args, &s_periodic_timer);
    esp_timer_start_periodic(s_periodic_timer, 1000000ULL); /* 微秒 */

    ESP_LOGI(TAG, "Started periodic timer: period=%" PRIu64 " us", 1000000ULL);

    /* app_main 返回后由 IDF 删除；esp_timer 和 led_task 继续运行。 */
}
