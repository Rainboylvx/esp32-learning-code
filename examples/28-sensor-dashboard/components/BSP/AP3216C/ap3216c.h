/*
 * AP3216C BSP 接口：环境光 + 接近传感器的一帧读数。
 *
 * 返回值只描述 I2C 通信：ESP_OK 表示 6 个字节都到了，其他为驱动错误码。
 * valid 位来自芯片自身的溢出标志，上层靠它把「读到 0」和「这次不可信」分开。
 */
#pragma once
#include "bus.h"

typedef struct {
    uint16_t als, ir, ps;
    bool ir_valid, ps_valid;
} light_sample_t;

void light_open(i2c_master_bus_handle_t bus);
void light_reset(void);
esp_err_t light_read(light_sample_t *out);
