/*
 * serial BSP：UART0 命令行 + 板载 LED 电平。
 */
#include "serial.h"

#include "driver/gpio.h"
#include "driver/uart.h"
#include "freertos/FreeRTOS.h"
#include "sdkconfig.h"

void serial_init(void)
{
    uart_param_config(UART_NUM_0, &(uart_config_t){
        .baud_rate = 115200,
        .data_bits = UART_DATA_8_BITS,
        .parity = UART_PARITY_DISABLE,
        .stop_bits = UART_STOP_BITS_1,
        .flow_ctrl = UART_HW_FLOWCTRL_DISABLE,
        .source_clk = UART_SCLK_DEFAULT,
    });
    uart_set_pin(UART_NUM_0, CONFIG_LESSON_UART_TX, CONFIG_LESSON_UART_RX,
                 UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    uart_driver_install(UART_NUM_0, 1024, 0, 0, NULL, 0);
    gpio_set_direction(CONFIG_LESSON_LED, GPIO_MODE_OUTPUT);
    gpio_set_level(CONFIG_LESSON_LED, 1); /* GPIO1 低电平点亮，上电先熄灭 */
}

int serial_read(void *data, unsigned capacity)
{
    return uart_read_bytes(UART_NUM_0, data, capacity, pdMS_TO_TICKS(20));
}

void serial_echo(unsigned char value) { uart_write_bytes(UART_NUM_0, &value, 1); }

void serial_led(bool on) { gpio_set_level(CONFIG_LESSON_LED, on ? 0 : 1); }
