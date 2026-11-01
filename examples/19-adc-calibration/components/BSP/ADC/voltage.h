/*
 * ADC BSP 接口：把「读一个引脚的电压」包装成已校准的毫伏值。
 *
 * 初始化失败（校准曲线建不起来）不阻断采样，只是退化成只有 raw。
 */
#pragma once

#include <stdbool.h>

void voltage_init(void);

/*
 * 采样一次并返回平均值。
 *
 * 返回 true 表示 *millivolts 有效；返回 false 表示没有校准曲线，此时只有 *raw 有意义。
 */
bool voltage_read(int *raw, int *millivolts);
