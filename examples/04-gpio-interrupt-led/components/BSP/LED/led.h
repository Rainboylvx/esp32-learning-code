/*
 * LED BSP 接口。
 *
 * 屏蔽「LED 接哪个引脚、高电平还是低电平点亮」这类板级差异，
 * 上层只关心「亮」和「灭」。
 */
#pragma once

#include <stdbool.h>

/* 将板载用户 LED 配置为输出，并默认熄灭。 */
void led_init(void);

/* 设置 LED 状态：on = true 点亮，false 熄灭（内部已处理低电平点亮）。 */
void led_set(bool on);
