#include "temp.h"

#include "driver/temperature_sensor.h"

static temperature_sensor_handle_t s_sensor;

void chip_temp_init(void)
{
    /* 请求测量区间，由驱动选择合适的量程档位。 */
    temperature_sensor_install(&(temperature_sensor_config_t)
                                   TEMPERATURE_SENSOR_CONFIG_DEFAULT(-10, 80),
                               &s_sensor);
    temperature_sensor_enable(s_sensor);
}

bool chip_temp_read(float *celsius)
{
    return temperature_sensor_get_celsius(s_sensor, celsius) == ESP_OK;
}
