/*
 * XL9555 扩展 IO 的 BSP 接口：只暴露「按位改输出」与「整口读」。
 *
 * 仅修改 mask 中的位；读改写不是原子操作，所有调用必须串行。
 */
#pragma once
#include "bus.h"

void exio_init(i2c_master_bus_handle_t bus);
void exio_output(uint16_t mask, uint16_t value);
