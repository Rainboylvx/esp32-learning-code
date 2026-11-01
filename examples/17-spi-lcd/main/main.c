/*
 * 17-spi-lcd —— 用纯色填充画面，量 SPI 刷屏的实际吞吐。
 *
 * 数据通路：lcd_fill() 发列/行窗口命令 -> 循环推 RGB565 像素 -> 屏内 GRAM。
 * 每填一屏打一次耗时，五色循环一轮，用来对比不同数据量下的实际速率。
 */
#include "sdkconfig.h"

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "exio.h"
#include "lcd.h"

void app_main(void)
{
    i2c_master_bus_handle_t bus;
    bus_init(0, CONFIG_LESSON_I2C_SDA, CONFIG_LESSON_I2C_SCL, &bus);
    exio_init(bus);
    lcd_init();

    const uint16_t colors[] = {0xf800, 0x07e0, 0x001f, 0xffff, 0}; /* 红 绿 蓝 白 黑 */
    while (1)
        for (int i = 0; i < 5; i++) {
            int64_t begin = esp_timer_get_time();
            lcd_fill(colors[i]);
            ESP_LOGI("lcd", "RGB565=0x%04x fill=%lld us", colors[i], esp_timer_get_time() - begin);
            vTaskDelay(pdMS_TO_TICKS(1000));
        }
}
