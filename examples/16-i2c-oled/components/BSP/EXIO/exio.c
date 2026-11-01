/*
 * XL9555 扩展 IO 实现。
 *
 * 16 位端口在两个 8 位寄存器里，低字节在前，所以每次都要整体读改写。
 */
#include "exio.h"

static i2c_master_dev_handle_t s_dev;

static void update(uint8_t reg, uint16_t mask, uint16_t value)
{
    uint8_t b[2];
    reg_read(s_dev, reg, b, 2);
    uint16_t old = b[0] | ((uint16_t)b[1] << 8);
    uint16_t next = (old & ~mask) | (value & mask);
    uint8_t packet[] = {reg, next & 255, next >> 8};
    i2c_master_transmit(s_dev, packet, sizeof(packet), 50);
}

void exio_init(i2c_master_bus_handle_t bus)
{
    bus_device(bus, 0x20, &s_dev);
}

void exio_output(uint16_t mask, uint16_t value)
{
    // 先预置输出锁存器，再切换输出方向，避免瞬间输出错误电平。
    update(2, mask, value);
    update(6, mask, 0); // 配置位 0=输出，1=输入。
}

void exio_read(uint16_t *value)
{
    uint8_t b[2];
    reg_read(s_dev, 0, b, 2);
    *value = b[0] | ((uint16_t)b[1] << 8);
}
