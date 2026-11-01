/*
 * ADC BSP 接口：把「读一个引脚的电压」包装成已校准的毫伏值。
 *
 * 初始化失败（校准曲线建不起来）不阻断采样，只是退化成只有 raw。
 */
#pragma once

#include "esp_err.h"

void voltage_init(void);

/*
 * 采样 16 次取平均。
 *
 * ESP_OK：*raw 与 *millivolts 都有效；
 * ESP_ERR_NOT_SUPPORTED：芯片没有出厂校准数据（*raw 仍然有效，*millivolts 为 0）；
 * 其他：ADC 驱动错误码，此时两个输出参数都不保证有意义。
 */
esp_err_t voltage_read(int *raw, int *millivolts);
