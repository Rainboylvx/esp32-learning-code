/*
 * ST7789V SPI LCD 接口：初始化，以及用纯色填充整屏来测吞吐。
 */
#pragma once

#include <stdint.h>

void lcd_init(void);
void lcd_fill(uint16_t rgb565);
