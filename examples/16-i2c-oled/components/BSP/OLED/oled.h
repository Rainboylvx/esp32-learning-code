/*
 * SSD1306 OLED 接口：先画进本地帧缓存，再整帧推到屏上。
 */
#pragma once

#include "bus.h"

void oled_open(i2c_master_bus_handle_t bus);
void oled_reset(void);
void oled_clear(void);
void oled_text(int column, int page, const char *text);
void oled_refresh(void);
