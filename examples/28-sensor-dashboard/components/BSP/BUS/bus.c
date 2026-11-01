#include "bus.h"

void bus_init(int port, int sda, int scl, i2c_master_bus_handle_t *out)
{
    i2c_new_master_bus(&(i2c_master_bus_config_t){
        .i2c_port = port,
        .sda_io_num = sda,
        .scl_io_num = scl,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7, /* 100 kHz 下滤掉短于 70 ns 的毛刺 */
        .flags.enable_internal_pullup = true,
    }, out); /* 内部弱上拉只作辅助，板载 2.2k 电阻才是主要上拉 */
}

void bus_device(i2c_master_bus_handle_t bus, uint8_t address, i2c_master_dev_handle_t *out)
{
    i2c_master_bus_add_device(bus, &(i2c_device_config_t){
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = address,
        .scl_speed_hz = 100000,
    }, out);
}

esp_err_t reg_read(i2c_master_dev_handle_t dev, uint8_t reg, void *data, size_t size)
{
    /* 一次事务包含写寄存器地址、重复 START、读取数据；50 ms 后必须返回。 */
    return i2c_master_transmit_receive(dev, &reg, 1, data, size, 50);
}

esp_err_t reg_write(i2c_master_dev_handle_t dev, uint8_t reg, uint8_t value)
{
    uint8_t packet[] = {reg, value};
    return i2c_master_transmit(dev, packet, sizeof(packet), 50);
}
