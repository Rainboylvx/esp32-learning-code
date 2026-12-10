#include "bus.h"

esp_err_t bus_init(int port, int sda, int scl, i2c_master_bus_handle_t *out)
{
    i2c_master_bus_config_t c = {.i2c_port=port, .sda_io_num=sda, .scl_io_num=scl,
        .clk_source=I2C_CLK_SRC_DEFAULT, .glitch_ignore_cnt=7,
        .flags.enable_internal_pullup=true};
    // 内部弱上拉只作为辅助；板载 2.2k 电阻才是主要上拉。
    return i2c_new_master_bus(&c, out);
}

esp_err_t bus_device(i2c_master_bus_handle_t bus, uint8_t address, i2c_master_dev_handle_t *out)
{
    i2c_device_config_t c = {.dev_addr_length=I2C_ADDR_BIT_LEN_7,
        .device_address=address, .scl_speed_hz=100000};
    return i2c_master_bus_add_device(bus, &c, out);
}

esp_err_t reg_read(i2c_master_dev_handle_t dev, uint8_t reg, void *data, size_t n)
{
    // 一次事务包含写寄存器地址、重复 START、读取数据；50 ms 后必须返回。
    return i2c_master_transmit_receive(dev, &reg, 1, data, n, 50);
}
