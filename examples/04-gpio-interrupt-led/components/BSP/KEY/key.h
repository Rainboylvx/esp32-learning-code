/*
 * KEY BSP 接口：BOOT 键的下降沿中断。
 *
 * 中断只负责把「按下了一次」投进调用方给的队列；消抖与等松手在任务上下文完成。
 */
#pragma once

#include <stdbool.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

/*
 * 配置 BOOT 键为下降沿中断，并把触发时的引脚号投递到 event_queue。
 *
 * event_queue 由调用方创建并持有，元素类型必须是 uint32_t。
 */
void key_init(QueueHandle_t event_queue);

/*
 * 确认这次按下是真的，并阻塞到松手，让「长按只算一次」由这里保证。
 *
 * 返回 false 表示这次边沿只是抖动，调用方直接丢弃该事件即可。
 */
bool key_confirm_press(void);
