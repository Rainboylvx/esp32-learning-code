/*
 * QMA6100P BSP 接口：三轴加速度，单位 g。
 *
 * 芯片固定接在总线 0 上，选量程、改 ODR、读寄存器都在实现里，
 * 上层只拿一个加速度值。
 */
#pragma once
#include "bus.h"

typedef struct {
    float x, y, z;
} acceleration_t;

void motion_open(i2c_master_bus_handle_t bus);
void motion_reset(void);
void motion_read(acceleration_t *out);
