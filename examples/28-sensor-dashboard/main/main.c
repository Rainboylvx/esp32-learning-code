/*
 * 28-sensor-dashboard —— 多传感器采集 + OLED 看板
 *
 * 数据通路：每个传感器一个 sample_task，把读数封成 sample_event_t 投进队列；
 *           app_main 的调度循环消费队列、做 2 s 一次的上报和 200 ms 一次的刷新。
 *
 * 采集和显示解耦：屏幕失联或某一路掉线都不影响其余传感器继续采样。
 */
#include "sdkconfig.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

#include "ap3216c.h"
#include "esp_log.h"
#include "esp_err.h"
#include "esp_timer.h"
#include "exio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "oled.h"
#include "qma6100p.h"
#include "temp.h"

static const char *TAG = "dashboard";

typedef enum { LIGHT, MOTION, CHIP, SENSOR_COUNT } sensor_id_t;

typedef struct {
    sensor_id_t id;
    int64_t sampled_us;
    float x, y, z;
    esp_err_t error; /* ESP_OK 表示这一帧有效，其余为采集失败的原因 */
} sample_event_t;

static QueueHandle_t s_samples;

static void sample_task(void *arg)
{
    sensor_id_t id = (sensor_id_t)(intptr_t)arg;
    const int periods[] = {200, 100, 1000}; /* 采集周期 ms，按 sensor_id_t 下标取 */
    bool ready = id == CHIP; /* 片上温度不靠 I2C，上电即可读 */
    TickType_t wake = xTaskGetTickCount();

    while (1) {
        sample_event_t e = {.id = id, .sampled_us = esp_timer_get_time()};
        if (!ready) {
            /* 器件可能晚于上电才应答，每轮都试一次复位，成功后再开始读数。 */
            if (id == LIGHT) {
                light_reset();
            } else {
                motion_reset();
            }
            ready = true;
        }
        if (id == LIGHT) {
            light_sample_t v;
            e.error = light_read(&v);
            e.x = v.als;
            e.y = v.ps;
            e.z = v.ps_valid;
        } else if (id == MOTION) {
            acceleration_t v;
            e.error = motion_read(&v);
            e.x = v.x;
            e.y = v.y;
            e.z = v.z;
        } else {
            e.error = chip_temp_read(&e.x);
        }
        if (e.error != ESP_OK && id != CHIP) {
            ready = false;
        }

        /* 队列按值复制；局部变量离开本轮后不会留下悬空指针。 */
        if (xQueueSend(s_samples, &e, pdMS_TO_TICKS(10)) != pdTRUE) {
            ESP_LOGW(TAG, "queue full, id=%d", id);
        }
        vTaskDelayUntil(&wake, pdMS_TO_TICKS(e.error == ESP_OK ? periods[id] : 1000));
    }
}

void app_main(void)
{
    i2c_master_bus_handle_t sensors, display;

    bus_init(0, CONFIG_LESSON_I2C_SDA, CONFIG_LESSON_I2C_SCL, &sensors);
    bus_init(1, CONFIG_LESSON_OLED_SDA, CONFIG_LESSON_OLED_SCL, &display);
    /* 注册句柄不会要求器件在线；实际通信在各自任务中完成，便于断线后恢复。 */
    light_open(sensors);
    motion_open(sensors);
    exio_init(sensors);
    oled_open(display);
    chip_temp_init();

    s_samples = xQueueCreate(32, sizeof(sample_event_t));
    for (int id = 0; id < SENSOR_COUNT; id++) {
        xTaskCreate(sample_task, "sample", 4096, (void *)(intptr_t)id, 4, NULL);
    }

    sample_event_t latest[SENSOR_COUNT] = {0};
    bool seen[SENSOR_COUNT] = {0}, screen_ready = false;
    int64_t next_refresh_us = 0, next_retry_us = 0, next_log_us = 0;

    while (1) {
        sample_event_t e;
        if (xQueueReceive(s_samples, &e, pdMS_TO_TICKS(20)) == pdTRUE) {
            latest[e.id] = e;
            seen[e.id] = true;
        }
        int64_t now = esp_timer_get_time();

        /* 即使屏幕失联，仍持续消费事件；重试限频为 1 秒一次。 */
        if (!screen_ready && now >= next_retry_us) {
            screen_ready = oled_reset() == ESP_OK;
            next_retry_us = now + 1000000;
        }
        if (now >= next_log_us) {
            for (int i = 0; i < SENSOR_COUNT; i++) {
                ESP_LOGI(TAG, "id=%d seen=%d status=%s x=%.2f age=%lld ms", i, seen[i],
                         esp_err_to_name(latest[i].error), latest[i].x,
                         (now - latest[i].sampled_us) / 1000);
            }
            next_log_us = now + 2000000;
        }
        if (!screen_ready || now < next_refresh_us) {
            continue;
        }
        next_refresh_us = now + 200000;

        oled_clear();
        oled_text(0, 0, "SENSOR DASHBOARD");
        const char *labels[] = {"ALS", "X G", "CHIP C"};
        for (int i = 0; i < SENSOR_COUNT; i++) {
            char text[32];
            if (!seen[i]) {
                snprintf(text, sizeof(text), "%s WAIT", labels[i]);
            } else if (latest[i].error != ESP_OK) {
                snprintf(text, sizeof(text), "%s ERR", labels[i]);
            } else if (now - latest[i].sampled_us > 3000000) {
                snprintf(text, sizeof(text), "%s STALE", labels[i]);
            } else {
                snprintf(text, sizeof(text), "%s %.2f", labels[i], latest[i].x);
            }
            oled_text(0, 2 + i * 2, text);
        }
        if (oled_refresh() != ESP_OK) {
            screen_ready = false;
            next_retry_us = now + 1000000;
        }
    }
}
