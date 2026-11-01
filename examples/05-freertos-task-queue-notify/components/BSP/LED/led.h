/*
 * LED BSP：板载红色 LED 接 GPIO1，低电平点亮。
 */
#pragma once

#include <stdbool.h>

/* 配置板载 LED 为输出并默认熄灭。 */
void led_init(void);

/* on = true 点亮，false 熄灭（低电平点亮的极性由 BSP 内部处理）。 */
void led_set(bool on);
