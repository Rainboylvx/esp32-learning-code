/*
 * KEY BSP 接口：把 BOOT 键的采样消抖包装成「一次按键」。
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

/* 配置 BOOT 键为上拉输入。 */
void key_init(void);

/* 由唯一任务每 10 ms 左右调用。返回一次稳定按下；内部不延时。 */
bool key_poll(int64_t now_us);
