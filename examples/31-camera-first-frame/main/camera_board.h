#pragma once

#include "esp_camera.h"
#include "esp_err.h"

extern const camera_config_t dnesp32s3_camera_config;
esp_err_t camera_board_prepare(void);
esp_err_t camera_board_reset_spi_lcd(void);
