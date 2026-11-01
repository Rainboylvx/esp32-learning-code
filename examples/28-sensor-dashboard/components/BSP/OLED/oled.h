/*
 * SSD1306 OLED BSP 接口：3x5 自制字模 + 整屏 1 KB 帧缓冲。
 *
 * 调用顺序是 clear() -> text() -> refresh()；帧缓冲归本模块私有，
 * 上层不需要知道页/列的寻址方式。
 */
#pragma once
#include "bus.h"

/* 屏幕可能没插或掉线，所以刷新路径的返回值只是「这一帧送成功了吗」。 */
void oled_open(i2c_master_bus_handle_t bus);
bool oled_reset(void);
void oled_clear(void);
void oled_text(int column, int page, const char *text);
bool oled_refresh(void);
