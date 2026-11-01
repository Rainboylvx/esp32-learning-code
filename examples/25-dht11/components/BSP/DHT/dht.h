/*
 * DHT11 BSP 接口：主机发起起始信号，读回 40 位并校验。
 */
#pragma once

#include <stdbool.h>

void dht_init(void);

/* 读一次温湿度；校验和或量程检查不通过时返回 false，且不写输出参数。 */
bool dht_read(float *temperature, float *humidity);
