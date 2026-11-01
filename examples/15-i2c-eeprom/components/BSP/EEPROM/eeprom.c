/*
 * AT24C02 EEPROM 实现。
 *
 * 写操作按 8 字节页拆分，每页写完要轮询应答等内部写周期结束。
 */
#include "eeprom.h"

#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static i2c_master_dev_handle_t s_dev;
static i2c_master_bus_handle_t s_bus;

void eeprom_open(i2c_master_bus_handle_t bus)
{
    s_bus = bus;
    bus_device(bus, 0x50, &s_dev);
}

void eeprom_read(size_t address, void *data, size_t n)
{
    if (!data || !n || address >= 256 || n > 256 - address) return;
    reg_read(s_dev, (uint8_t)address, data, n);
}

void eeprom_write(size_t address, const void *data, size_t n)
{
    if (!data || !n || address >= 256 || n > 256 - address) return;

    const uint8_t *p = data;
    while (n) {
        size_t chunk = 8 - address % 8; // AT24C02 一页只有 8 字节，不能跨页发一次写命令。
        if (chunk > n) chunk = n;
        uint8_t packet[9] = {(uint8_t)address};
        memcpy(packet + 1, p, chunk);
        i2c_master_transmit(s_dev, packet, chunk + 1, 50);

        // 写周期内芯片 NACK 是正常忙状态；最多等约 20 ms，不能无限等。
        for (int attempt = 0; attempt < 10; attempt++) {
            vTaskDelay(pdMS_TO_TICKS(2));
            if (i2c_master_probe(s_bus, 0x50, 2) == ESP_OK) break;
        }
        address += chunk; p += chunk; n -= chunk;
    }
}
