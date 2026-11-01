/*
 * DHT11 BSP 接口：主机发起起始信号，读回 40 位并校验。
 */
#pragma once

#include "esp_err.h"

void dht_init(void);

/*
 * 读一次温湿度，失败时不写输出参数。
 *
 * ESP_OK 成功；ESP_ERR_TIMEOUT 响应时序不对（器件未接或线太长）；
 * ESP_ERR_INVALID_CRC 校验和不符；ESP_ERR_INVALID_RESPONSE 超出器件量程。
 */
esp_err_t dht_read(float *temperature, float *humidity);
