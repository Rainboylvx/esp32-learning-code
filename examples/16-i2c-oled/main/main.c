/*
 * 16-i2c-oled —— 两条 I2C 总线：总线 0 带 XL9555 管 OLED 复位，总线 1 直连屏。
 *
 * 数据通路：oled_text() 写帧缓存 -> oled_refresh() 整帧推给 0x3c；
 *           每 500 ms 重画一屏，其中计数和开跑时长是实时值。
 */
#include "sdkconfig.h"

#include <stdio.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "exio.h"
#include "oled.h"

void app_main(void)
{
    i2c_master_bus_handle_t onboard, display;
    bus_init(0, CONFIG_LESSON_I2C_SDA, CONFIG_LESSON_I2C_SCL, &onboard);
    exio_init(onboard);
    bus_init(1, CONFIG_LESSON_OLED_SDA, CONFIG_LESSON_OLED_SCL, &display);
    oled_open(display);
    oled_reset();

    uint32_t count = 0;
    while (1) {
        char text[32];
        oled_clear(); // 只清 RAM，不会立即让屏幕黑掉。
        oled_text(0, 0, "DNESP32S3 OLED");
        snprintf(text, sizeof(text), "COUNT %lu", (unsigned long)count++);
        oled_text(0, 2, text);
        snprintf(text, sizeof(text), "UPTIME %lld S", esp_timer_get_time() / 1000000);
        oled_text(0, 4, text);
        oled_refresh();
        vTaskDelay(pdMS_TO_TICKS(500));
    }
}
