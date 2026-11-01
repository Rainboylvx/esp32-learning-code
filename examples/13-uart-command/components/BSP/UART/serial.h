#pragma once

#include <stdbool.h>

/* 配置 UART0：115200 8N1，TX/RX 走 Kconfig 引脚，并把 LED 引脚设为输出、默认熄灭。 */
void serial_init(void);

/* 读取最多 capacity 字节，最多阻塞 20 ms；返回实际字节数。 */
int serial_read(void *data, unsigned capacity);

/* 回显一个字节。 */
void serial_echo(unsigned char value);

/* 设置板载 LED：on = true 点亮（内部已处理低电平点亮）。 */
void serial_led(bool on);
