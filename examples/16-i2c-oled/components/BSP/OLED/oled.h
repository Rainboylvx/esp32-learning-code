/*
 * SSD1306 OLED 接口：在帧缓存中绘图，再把变化的页送到屏上。
 */
#pragma once

#include <stdbool.h>

#include "bus.h"

enum {
    OLED_WIDTH = 128,
    OLED_HEIGHT = 64,
};

esp_err_t oled_open(i2c_master_bus_handle_t bus);
esp_err_t oled_reset(void);
void oled_clear(void);
void oled_pixel(int pixel_x, int pixel_y, bool on);
void oled_text(int column, int page, const char *text);
void oled_text_scaled(int origin_x, int origin_y, int scale, const char *text);
esp_err_t oled_refresh(void);
