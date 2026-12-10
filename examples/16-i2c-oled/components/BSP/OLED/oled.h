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

/* 3×5 小字模：oled_text 按页写，oled_text_scaled 按像素写并放大。 */
void oled_text(int column, int page, const char *text);
void oled_text_scaled(int origin_x, int origin_y, int scale, const char *text);
int oled_text_scaled_width(int scale, const char *text);
void oled_text_scaled_center(int origin_y, int scale, const char *text);
void oled_text_center(int page, const char *text);

/* 5×7 大字模：比 3×5 多两行，放大后笔画比例正常，适合做标题。 */
void oled_text5x7(int origin_x, int origin_y, int scale, const char *text);
int oled_text5x7_width(int scale, const char *text);
void oled_text5x7_center(int origin_y, int scale, const char *text);

/* 几何图元：圆心/半径直接给像素，半径可以随便改而不必重画点阵。 */
void oled_hline(int x_start, int x_end, int y, bool on);
void oled_circle(int center_x, int center_y, int radius, bool on);
void oled_disc(int center_x, int center_y, int radius, bool on);
void oled_arc(int center_x, int center_y, int radius, int from_degree, int to_degree, bool on);

esp_err_t oled_refresh(void);
