/*
 * 15-i2c-eeprom —— 掉电不丢的 AT24C02，按键触发写入后读回校验。
 *
 * 数据通路：BOOT(GPIO0) -> eeprom_write() 跨三页写入 -> eeprom_read() 回读比对。
 * 上电先打印上次存下的字节，断电再上电即可看到它还在。
 */
#include "sdkconfig.h"

#include <stdbool.h>
#include <string.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "driver/gpio.h"
#include "eeprom.h"

void app_main(void)
{
    i2c_master_bus_handle_t bus;
    bus_init(0, CONFIG_LESSON_I2C_SDA, CONFIG_LESSON_I2C_SCL, &bus);
    eeprom_open(bus);

    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << CONFIG_LESSON_KEY,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,   // 主循环轮询，不用中断
    };
    gpio_config(&config);

    const char message[] = "EEPROM-PERSIST"; // 含结尾 0，共 15 字节，从地址 6 开始跨三页。
    char data[sizeof(message)];
    eeprom_read(6, data, sizeof(data));
    ESP_LOG_BUFFER_HEX("saved", data, sizeof(data));

    ESP_LOGI("eeprom", "Press BOOT to write; power cycle to inspect saved bytes");

    bool previous = false;
    while (1) {
        bool pressed = gpio_get_level(CONFIG_LESSON_KEY) == 0;
        if (pressed && !previous) {
            vTaskDelay(pdMS_TO_TICKS(30)); /* 越过按键抖动区再确认 */
            if (gpio_get_level(CONFIG_LESSON_KEY) == 0) {
                eeprom_write(6, message, sizeof(message));
                eeprom_read(6, data, sizeof(data));
                ESP_LOGI("eeprom", "write + verify: %s",
                         memcmp(data, message, sizeof(data)) ? "MISMATCH" : "OK");
            }
        }
        previous = pressed;
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
