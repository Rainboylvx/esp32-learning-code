/*
 * I2C 主总线与寄存器读写的薄封装。
 *
 * 上层只关心「哪条总线、哪个 7 位地址、哪个寄存器」，不用重复填 IDF 的配置结构体。
 */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "driver/i2c_master.h"

void bus_init(int port, int sda, int scl, i2c_master_bus_handle_t *out);
void bus_device(i2c_master_bus_handle_t bus, uint8_t address, i2c_master_dev_handle_t *out);
void reg_read(i2c_master_dev_handle_t dev, uint8_t reg, void *data, size_t n);
