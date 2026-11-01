/*
 * QMA6100P BSP 接口：三轴加速度，单位 g。
 *
 * 返回 ESP_OK 表示 6 个字节都读到了，其他为 I2C 驱动错误码；
 * 上层据此把该路标成不可用，并保留失败原因。
 */
#pragma once
#include "bus.h"

typedef struct {
    float x, y, z;
} acceleration_t;

void motion_open(i2c_master_bus_handle_t bus);
void motion_reset(void);
esp_err_t motion_read(acceleration_t *out);
