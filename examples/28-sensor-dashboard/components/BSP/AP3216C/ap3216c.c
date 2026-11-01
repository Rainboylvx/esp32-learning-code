#include "ap3216c.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static i2c_master_dev_handle_t s_dev;

void light_open(i2c_master_bus_handle_t bus)
{
    bus_device(bus, 0x1e, &s_dev);
}

void light_reset(void)
{
    reg_write(s_dev, 0, 4); /* 软复位 */
    vTaskDelay(pdMS_TO_TICKS(10));
    reg_write(s_dev, 0, 3); /* 同时使能 ALS 与 PS */
    vTaskDelay(pdMS_TO_TICKS(120)); /* 首次转换完成后才能读 */
}

esp_err_t light_read(light_sample_t *out)
{
    uint8_t b[6];

    esp_err_t err = i2c_master_transmit_receive(s_dev, (uint8_t[]){0x0a}, 1, b, 6, 50);
    if (err != ESP_OK) {
        return err;
    }
    *out = (light_sample_t){
        .ir = ((uint16_t)b[1] << 2) | (b[0] & 3),
        .als = ((uint16_t)b[3] << 8) | b[2],
        .ps = ((uint16_t)(b[5] & 0x3f) << 4) | (b[4] & 0x0f),
        /* 高位是芯片的转换溢出标志，置位说明这次数值越界、不可信。 */
        .ir_valid = !(b[0] & 0x80),
        .ps_valid = !(b[4] & 0x40),
    };
    return ESP_OK;
}
