/*
 * AP3216C BSP 接口：挂到已有 I2C 总线上，按需复位与读取。
 */
#pragma once

#include "bus.h"

/* 一次采样的三路结果；*_valid 为 false 表示该通道溢出，数值不可信。 */
typedef struct {
    uint16_t als, ir, ps;
    bool ir_valid, ps_valid;
} light_sample_t;

void light_open(i2c_master_bus_handle_t bus);
void light_reset(void);
void light_read(light_sample_t *out);
