/* TEMP BSP 接口：片上温度传感器，读数单位摄氏度。 */
#pragma once

#include "esp_err.h"

void chip_temp_init(void);
esp_err_t chip_temp_read(float *celsius);
