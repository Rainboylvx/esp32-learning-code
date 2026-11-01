/*
 * 27-qma6100p —— 读三轴加速度，扣掉零偏后识别倾斜
 *
 * 数据通路：motion_read() -> 减去标定零偏 -> atan2 算 roll/pitch -> 日志判 LEVEL/TILTED。
 *
 * 上电后 3 秒要求板子静止、+Z 朝上，用 100 次读数当零偏基准。
 */
#include <math.h>
#include <stdbool.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "qma6100p.h"

static const char *TAG = "qma";

void app_main(void)
{
    i2c_master_bus_handle_t bus;

    bus_init(0, CONFIG_LESSON_I2C_SDA, CONFIG_LESSON_I2C_SCL, &bus);
    motion_open(bus);
    motion_reset();

    ESP_LOGI(TAG, "Keep board STILL, +Z UP for calibration in 3 seconds");
    vTaskDelay(pdMS_TO_TICKS(3000));

    acceleration_t bias = {0}, s;
    for (int i = 0; i < 100; i++) {
        motion_read(&s);
        bias.x += s.x / 100; bias.y += s.y / 100; bias.z += s.z / 100;
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    bias.z -= 1; /* 保留 +Z 方向的 1g 重力，不能把三个轴的均值都减到零 */

    while (1) {
        motion_read(&s);
        s.x -= bias.x; s.y -= bias.y; s.z -= bias.z;
        float roll = atan2f(s.y, s.z) * 57.29578f;
        float pitch = atan2f(-s.x, sqrtf(s.y * s.y + s.z * s.z)) * 57.29578f;
        ESP_LOGI(TAG, "g=(%.3f,%.3f,%.3f) roll=%.1f pitch=%.1f %s",
                 s.x, s.y, s.z, roll, pitch,
                 fabsf(roll) > 20 || fabsf(pitch) > 20 ? "TILTED" : "LEVEL");
        vTaskDelay(pdMS_TO_TICKS(200));
    }
}
