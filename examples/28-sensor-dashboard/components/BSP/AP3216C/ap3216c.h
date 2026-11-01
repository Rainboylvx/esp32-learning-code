/*
 * AP3216C BSP 接口：环境光 + 接近传感器的一帧读数。
 *
 * 返回 false 表示 I2C 短读；valid 位来自芯片自身的转换完成/溢出标志，
 * 上层靠它把「读到 0」和「这次读数不可信」区分开。
 */
#pragma once
#include "bus.h"

typedef struct {
    uint16_t als, ir, ps;
    bool ir_valid, ps_valid;
} light_sample_t;

void light_open(i2c_master_bus_handle_t bus);
void light_reset(void);
bool light_read(light_sample_t *out);
