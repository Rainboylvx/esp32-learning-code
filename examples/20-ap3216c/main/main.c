/*
 * 20-ap3216c —— 读板载 AP3216C 的环境光、红外与接近值。
 *
 * 数据通路：main 建 I2C 总线 -> light_open() 挂设备
 *           -> light_reset() 开启转换 -> light_read() 取六个字节并拆字段。
 */
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "ap3216c.h"

void app_main(void)
{
    i2c_master_bus_handle_t bus;
    bus_init(0, CONFIG_LESSON_I2C_SDA, CONFIG_LESSON_I2C_SCL, &bus);
    light_open(bus);

    while (1) {
        light_reset();
        light_sample_t s;
        light_read(&s);
        ESP_LOGI("light", "ALS=%u IR=%u valid=%d PS=%u valid=%d",
            s.als, s.ir, s.ir_valid, s.ps, s.ps_valid);
        vTaskDelay(pdMS_TO_TICKS(200));
    }
}
