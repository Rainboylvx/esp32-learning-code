/*
 * AP3216C BSP：环境光（ALS）、红外（IR）、接近（PS）三合一，走 I2C 寄存器。
 */
#include "ap3216c.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static i2c_master_dev_handle_t s_dev;

void light_open(i2c_master_bus_handle_t bus)
{
    bus_device(bus, 0x1e, &s_dev); /* 7 位从机地址 0x1e。 */
}

void light_reset(void)
{
    reg_write(s_dev, 0, 4); /* 软复位。 */
    vTaskDelay(pdMS_TO_TICKS(10));
    reg_write(s_dev, 0, 3); /* 开启 ALS + PS + IR 转换。 */
    vTaskDelay(pdMS_TO_TICKS(120)); /* 首次转换完成后才能读。 */
}

void light_read(light_sample_t *out)
{
    uint8_t b[6];
    reg_read(s_dev, 0x0a, b, 6);
    *out = (light_sample_t){
        .ir = ((uint16_t)b[1] << 2) | (b[0] & 3),
        .als = ((uint16_t)b[3] << 8) | b[2],
        .ps = ((b[5] & 63) << 4) | (b[4] & 15),
        .ir_valid = !(b[0] & 0x80), /* bit7 置位表示 IR 通道溢出。 */
        .ps_valid = !(b[4] & 0x40), /* bit6 置位表示 PS 通道溢出。 */
    };
}
