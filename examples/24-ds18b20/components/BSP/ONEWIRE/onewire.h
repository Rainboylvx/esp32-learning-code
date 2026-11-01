/*
 * 单总线 BSP 接口：一条 DQ 线上挂一片 DS18B20。
 */
#pragma once

#include <stdint.h>

#include "esp_err.h"

void ds_init(void);

/*
 * 完成一次「复位 -> 启动转换 -> 等 750 ms -> 读暂存器」，成功时写入摄氏度。
 *
 * ESP_OK 成功；ESP_ERR_NOT_FOUND 复位时没有器件应答；
 * ESP_ERR_INVALID_CRC 校验和不符；ESP_ERR_INVALID_RESPONSE 保留字节异常或超出量程。
 */
esp_err_t ds_read(float *celsius);

/* Dallas/Maxim CRC-8，供上层校验 ROM 码或暂存器；n = 0 时返回 0。 */
uint8_t ds_crc(const uint8_t *bytes, int n);
