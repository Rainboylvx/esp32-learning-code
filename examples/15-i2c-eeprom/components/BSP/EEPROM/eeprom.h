/*
 * AT24C02 EEPROM 接口：按字节地址读写，跨页由驱动自己拆包。
 */
#pragma once

#include <stddef.h>

#include "bus.h"

void eeprom_open(i2c_master_bus_handle_t bus);
void eeprom_read(size_t address, void *data, size_t n);
void eeprom_write(size_t address, const void *data, size_t n);
