/*
 * I2C 总线 BSP：两条物理总线（板载传感器用 0，OLED 用 1），设备地址均为 7 位。
 * 数据通路：上层给「寄存器号 + 缓冲」，这里补上设备地址后整包收发。
 */
#pragma once
#include "driver/i2c_master.h"
#include "esp_err.h"
void bus_init(int port, int sda, int scl, i2c_master_bus_handle_t *out);
void bus_device(i2c_master_bus_handle_t bus, uint8_t address, i2c_master_dev_handle_t *out);
/* 两个寄存器访问都把 I2C 驱动的错误码原样交回，调用方据此判断器件是否在线。 */
esp_err_t reg_read(i2c_master_dev_handle_t dev, uint8_t reg, void *data, size_t size);
esp_err_t reg_write(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t value);
