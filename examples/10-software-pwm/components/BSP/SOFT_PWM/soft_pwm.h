/*
 * SOFT_PWM BSP 接口：GPIO1 由此模块独占，逻辑亮度 0..SOFT_PWM_SLOTS。
 */
#pragma once

#define SOFT_PWM_SLOTS 20U /* 20 个时间槽，对应 5% 的亮度步进 */

/* 启动 PWM：先把引脚置为熄灭，再开 100 Hz 定时器。 */
void soft_pwm_init(void);

/* 设置点亮槽数（0=全灭，SOFT_PWM_SLOTS=全亮），在下一个周期边界生效。 */
void soft_pwm_set(unsigned slots_on);
