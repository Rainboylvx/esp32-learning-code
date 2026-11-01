/*
 * TEMP BSP：芯片内部温度传感器。
 *
 * 它测的是 die 温度，不是环境温度；读数为芯片自身发热后的结果，
 * 只适合做趋势参考，不能当环境温度计。
 */
#include "temp.h"

#include "driver/temperature_sensor.h"

static temperature_sensor_handle_t s_sensor;

void chip_temp_init(void)
{
    /* 请求测量区间，由驱动选择合适的量程档位。 */
    temperature_sensor_config_t c = TEMPERATURE_SENSOR_CONFIG_DEFAULT(-10, 80);
    temperature_sensor_install(&c, &s_sensor);
    temperature_sensor_enable(s_sensor);
}

void chip_temp_read(float *celsius)
{
    temperature_sensor_get_celsius(s_sensor, celsius);
}
