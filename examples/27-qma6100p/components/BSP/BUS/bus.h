/*
 * I2C 总线 BSP：一条板载总线（传感器与 OLED 共用），设备地址均为 7 位。
 * 数据通路：上层给「寄存器号 + 缓冲」，这里补上设备地址后整包收发。
 */
#pragma once
#include "driver/i2c_master.h"
void bus_init(int port, int sda, int scl, i2c_master_bus_handle_t *out);
void bus_device(i2c_master_bus_handle_t bus, uint8_t address, i2c_master_dev_handle_t *out);
void reg_read(i2c_master_dev_handle_t dev, uint8_t reg, void *data, size_t size);
void reg_write(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t value);
