/*
 * TEMP BSP 接口：芯片内部温度传感器。
 */
#pragma once

/* 安装并启用内部温度传感器。 */
void chip_temp_init(void);

/* 读取当前 die 温度（摄氏度）。 */
void chip_temp_read(float *celsius);
