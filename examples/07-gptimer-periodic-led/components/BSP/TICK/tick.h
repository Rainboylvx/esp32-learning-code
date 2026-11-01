/*
 * TICK BSP 接口：把 GPTimer 周期报警包装成「每隔 1 秒给 receiver 一次通知」。
 */
#pragma once

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* 创建后持续运行；receiver 必须在整个定时器生命周期内有效。 */
void tick_start(TaskHandle_t receiver);
