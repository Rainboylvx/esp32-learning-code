/*
 * SSD1306 OLED BSP 接口：3x5 自制字模 + 整屏 1 KB 帧缓冲。
 *
 * 调用顺序是 clear() -> text() -> refresh()；帧缓冲归本模块私有，
 * 上层不需要知道页/列的寻址方式。
 */
#pragma once
#include "bus.h"

/* 屏幕可能没插或掉线，初始化与刷新都返回 I2C 驱动的错误码。 */
void oled_open(i2c_master_bus_handle_t bus);
esp_err_t oled_reset(void);
void oled_clear(void);
void oled_text(int column, int page, const char *text);
esp_err_t oled_refresh(void);
