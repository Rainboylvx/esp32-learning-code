/*
 * 单总线 BSP 接口：一条 DQ 线上挂一片 DS18B20。
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

void ds_init(void);

/* 完成一次「复位 -> 启动转换 -> 等 750 ms -> 读暂存器」，成功返回 true 并写入摄氏度。 */
bool ds_read(float *celsius);

/* Dallas/Maxim CRC-8，供上层校验 ROM 码或暂存器；n = 0 时返回 0。 */
uint8_t ds_crc(const uint8_t *bytes, int n);
