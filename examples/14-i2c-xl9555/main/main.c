/*
 * 14-i2c-xl9555 —— I2C 总线上扫地址，并用 XL9555 扩展 IO 读 KEY0、控蜂鸣器。
 *
 * 数据通路：GPIO41/42 上的 I2C 总线 -> XL9555(0x20) 输入寄存器读按键
 *           -> 输出寄存器控制蜂鸣器。
 */
#include "sdkconfig.h"

#include <stdbool.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "exio.h"

void app_main(void)
{
    i2c_master_bus_handle_t bus;
    bus_init(0, CONFIG_LESSON_I2C_SDA, CONFIG_LESSON_I2C_SCL, &bus);

    for (int addr = 8; addr < 0x78; addr++)
        if (i2c_master_probe(bus, addr, 10) == ESP_OK) ESP_LOGI("scan", "ACK 0x%02x", addr);

    exio_init(bus);
    exio_output(0x0008, 0x0008); // 蜂鸣器默认关闭。

    uint16_t previous = 0xffff;
    while (1) {
        uint16_t value;
        exio_read(&value);
        // KEY0 接 IO1_7，按下为 0；控制 IO0_3 蜂鸣器，松开即关闭。
        bool pressed = !(value & 0x8000);
        exio_output(0x0008, pressed ? 0 : 0x0008);
        if (value != previous) ESP_LOGI("exio", "input=0x%04x KEY0=%d", value, pressed);
        previous = value;
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}
