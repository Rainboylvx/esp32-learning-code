/*
 * KEY BSP 接口：把 BOOT 键的 GPIO 边沿中断包装成「一次按键」。
 *
 * 上层不需要知道按键接哪个引脚、按下是高还是低，也不用管 ISR 怎么注册。
 */
#pragma once

#include <stdbool.h>

/* 配置 BOOT 键为上拉输入 + 下降沿中断，并创建内部事件队列。 */
void key_init(void);

/*
 * 阻塞到一次完整的按键后返回 true。
 *
 * 返回时按键已经消抖并且已经松开，所以「长按只算一次」由这里保证。
 * 返回 false 表示这次边沿只是抖动，调用方直接忽略即可。
 */
bool key_wait_press(void);
