/*
 * I2C 总线 BSP：总线、设备句柄与一次寄存器读写的薄封装。
 *
 * 两条物理总线：板载传感器用 0，OLED 用 1。设备地址均为 7 位。
 */
#include "bus.h"

void bus_init(int port, int sda, int scl, i2c_master_bus_handle_t *out)
{
    i2c_new_master_bus(&(i2c_master_bus_config_t){
        .i2c_port = port,
        .sda_io_num = sda,
        .scl_io_num = scl,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true, /* 内部弱上拉只作辅助，板载 2.2k 才是主要上拉。 */
    }, out);
}

void bus_device(i2c_master_bus_handle_t bus, uint8_t address, i2c_master_dev_handle_t *out)
{
    i2c_master_bus_add_device(bus, &(i2c_device_config_t){
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = address,
        .scl_speed_hz = 100000,
    }, out);
}

void reg_read(i2c_master_dev_handle_t dev, uint8_t reg, void *data, size_t n)
{
    /* 一次事务包含写寄存器地址、重复 START、读取数据；50 ms 后必须返回。 */
    i2c_master_transmit_receive(dev, &reg, 1, data, n, 50);
}

void reg_write(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t value)
{
    uint8_t data[] = {reg, value};
    i2c_master_transmit(dev, data, sizeof(data), 50);
}
