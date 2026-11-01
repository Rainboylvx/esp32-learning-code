/*
 * 13-uart-command —— UART0 命令行控制板载 LED
 *
 * 数据通路：serial_read() 取字节 -> 行缓冲/回显 -> 比对 on/off/help -> serial_led()。
 */

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "serial.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* UART 是字节流：一个 read 可能只含半条命令，也可能含多条命令。 */
void app_main(void)
{
    serial_init();
    char line[64];
    size_t used = 0;
    bool dropping = false;
    int64_t last = esp_timer_get_time();

    puts("Commands: on / off / help (press Enter)");
    while (1) {
        uint8_t bytes[64];
        int n = serial_read(bytes, sizeof(bytes));
        // 半条命令等 2 秒还没收完就丢弃，避免下一次输入被拼到旧前缀上。
        if ((used || dropping) && esp_timer_get_time() - last > 2000000) {
            used = 0;
            dropping = false;
            puts("\r\nERR incomplete line timed out");
        }
        for (int i = 0; i < n; i++) {
            unsigned char c = bytes[i];
            last = esp_timer_get_time();
            serial_echo(c); /* 终端关闭本地回显，避免显示两遍 */
            if (c == '\r' || c == '\n') {
                if (dropping) {
                    puts("\r\nERR line too long");
                } else if (used) {
                    line[used] = 0;
                    if (!strcmp(line, "on")) {
                        serial_led(true);
                        puts("\r\nLED ON");
                    } else if (!strcmp(line, "off")) {
                        serial_led(false);
                        puts("\r\nLED OFF");
                    } else if (!strcmp(line, "help")) {
                        puts("\r\non / off / help");
                    } else {
                        puts("\r\nERR unknown command");
                    }
                }
                used = 0;
                dropping = false;
            } else if (!dropping) {
                if (c == 8 || c == 127) {
                    if (used) used--; /* 退格只删缓冲，不删已回显的字符 */
                } else if (c >= 32 && c < 127) {
                    if (used < sizeof(line) - 1) {
                        line[used++] = c;
                    } else {
                        dropping = true; // 整行丢弃，不能执行被截断的前缀。
                    }
                }
            }
        }
    }
}
