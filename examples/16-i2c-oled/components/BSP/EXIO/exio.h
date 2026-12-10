/*
 * XL9555 扩展 IO 接口：把 16 位端口包装成带掩码的位操作。
 */
#pragma once

#include <stdint.h>

#include "bus.h"

esp_err_t exio_init(i2c_master_bus_handle_t bus);

/* 仅修改 mask 中的位；应用必须串行调用，读改写不是原子操作。 */
esp_err_t exio_output(uint16_t mask, uint16_t value);
esp_err_t exio_read(uint16_t *value);
