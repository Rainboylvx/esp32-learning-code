/*
 * 18-rtc-system-time —— 系统时间与深睡眠计时
 *
 * 数据通路：setenv/tzset 设 CST-8 -> 必要时写演示时间 -> 每秒打印 -> 定时 10 s 深睡眠唤醒。
 */

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>
#include <time.h>

#include "esp_attr.h"
#include "esp_log.h"
#include "esp_sleep.h"
#include "esp_system.h"
#include "esp_timer.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* 深睡眠会复位 CPU，只有 RTC 慢速内存能跨过唤醒保留计数。 */
RTC_DATA_ATTR static unsigned wake_count;

void app_main(void)
{
    setenv("TZ", "CST-8", 1); // POSIX 时区符号与通常的 UTC+8 写法方向相反。
    tzset();
    time_t now;
    time(&now);
    // 仅在未校时状态设置示例时间，不能每次启动都覆盖已经前进的 RTC。
    if (now < 1700000000) {
        struct tm initial = {.tm_year = 2026 - 1900, .tm_mon = 9, .tm_mday = 24, .tm_hour = 12};
        struct timeval tv = {.tv_sec = mktime(&initial)};
        settimeofday(&tv, NULL);
        ESP_LOGW("rtc", "Using DEMO time; replace with actual time or SNTP");
    }
    ESP_LOGI("rtc", "reset=%d wake_count=%u", esp_reset_reason(), wake_count++);
    for (int i = 0; i < 5; i++) {
        time(&now);
        struct tm local;
        localtime_r(&now, &local);
        char text[40];
        strftime(text, sizeof(text), "%Y-%m-%d %H:%M:%S", &local);
        ESP_LOGI("rtc", "%s", text);
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
    ESP_LOGI("rtc", "deep sleep 10 seconds; disconnecting power loses time");
    esp_sleep_enable_timer_wakeup(10000000);
    esp_deep_sleep_start();
}
