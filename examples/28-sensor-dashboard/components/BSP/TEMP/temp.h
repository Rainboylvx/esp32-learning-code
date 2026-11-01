/* TEMP BSP 接口：片上温度传感器，读数单位摄氏度。 */
#pragma once

#include <stdbool.h>

void chip_temp_init(void);
bool chip_temp_read(float *celsius);
