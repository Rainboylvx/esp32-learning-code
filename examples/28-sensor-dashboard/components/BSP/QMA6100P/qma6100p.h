/*
 * QMA6100P BSP 接口：三轴加速度，单位 g。
 *
 * 返回 false 表示这次读数没拿到（器件掉线），上层据此把该路标成不可用；
 * 硬件本身不上报错误码，所以不借用 esp_err_t。
 */
#pragma once
#include "bus.h"

typedef struct {
    float x, y, z;
} acceleration_t;

void motion_open(i2c_master_bus_handle_t bus);
void motion_reset(void);
bool motion_read(acceleration_t *out);
