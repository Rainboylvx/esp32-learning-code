#pragma once
#include <stdint.h>

// 10 位占空比分辨率，统一约定 0=灭、1023=最大亮度。
#define PWM_LED_MAX 1023U

void pwm_led_init(void);
void pwm_led_set(uint32_t brightness); /* 入参须在 0..PWM_LED_MAX */
