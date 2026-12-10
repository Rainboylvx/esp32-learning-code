#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

enum {
    LCD_WIDTH = 320,
    LCD_HEIGHT = 240,
    LCD_FRAME_BYTES = LCD_WIDTH * LCD_HEIGHT * 2,
};

esp_err_t spi_lcd_bus_init(void);
esp_err_t spi_lcd_select_panel(bool ili9341);
esp_err_t spi_lcd_show_frame(const uint8_t *rgb565);
esp_err_t spi_lcd_test_colors(void);
