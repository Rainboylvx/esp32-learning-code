#pragma once
#include "pwm_led.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

void fade_init(TaskHandle_t receiver);
// 越界亮度或非正时长直接忽略；ledc_* 的返回值教学版不检查。
void fade_to(uint32_t brightness, int duration_ms);
void fade_stop(void);
