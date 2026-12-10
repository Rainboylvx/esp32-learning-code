/*
 * XL9555 扩展 IO 实现。
 *
 * 16 位端口在两个 8 位寄存器里，低字节在前，所以每次都要整体读改写。
 */
#include "exio.h"

static i2c_master_dev_handle_t s_dev;

static esp_err_t update(uint8_t reg, uint16_t mask, uint16_t value)
{
    uint8_t b[2];
    esp_err_t result = reg_read(s_dev, reg, b, sizeof(b));
    if (result != ESP_OK) {
        return result;
    }
    uint16_t old = b[0] | ((uint16_t)b[1] << 8);
    uint16_t next = (old & ~mask) | (value & mask);
    uint8_t packet[] = {reg, next & 255, next >> 8};
    return i2c_master_transmit(s_dev, packet, sizeof(packet), 50);
}

esp_err_t exio_init(i2c_master_bus_handle_t bus)
{
    return bus_device(bus, 0x20, &s_dev);
}

esp_err_t exio_output(uint16_t mask, uint16_t value)
{
    // 先预置输出锁存器，再切换输出方向，避免瞬间输出错误电平。
    esp_err_t result = update(2, mask, value);
    if (result != ESP_OK) {
        return result;
    }
    return update(6, mask, 0); // 配置位 0=输出，1=输入。
}

esp_err_t exio_read(uint16_t *value)
{
    uint8_t b[2];
    esp_err_t result = reg_read(s_dev, 0, b, sizeof(b));
    if (result != ESP_OK) {
        return result;
    }
    *value = b[0] | ((uint16_t)b[1] << 8);
    return ESP_OK;
}
