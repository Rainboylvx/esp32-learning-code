/*
 * QMA6100P BSP 实现：加速度计的上电序列与寄存器解码。
 *
 * 读数是「小端 int16 + 左对齐 14 位 + 1024 LSB/g」，所以先拼 int16 再右移。
 */
#include "qma6100p.h"

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static i2c_master_dev_handle_t s_dev;

/* i2c_master_transmit_receive() 返回实际读到的字节数，短读就是器件没应答。 */
static bool reg_read_ok(uint8_t reg, void *data, size_t size)
{
    return i2c_master_transmit_receive(s_dev, &reg, 1, data, size, 50) == size;
}

void motion_open(i2c_master_bus_handle_t bus)
{
    bus_device(bus, 0x12, &s_dev);
}

void motion_reset(void)
{
    /* 软复位写在 0x36，写 0 才解除，两次之间必须等芯片自己拉稳。 */
    reg_write(s_dev, 0x36, 0xb6);
    vTaskDelay(pdMS_TO_TICKS(5));
    reg_write(s_dev, 0x36, 0);
    vTaskDelay(pdMS_TO_TICKS(10));

    /* 教材的芯片上电序列：进配置态 -> 各功能块参数 -> 提交 -> 回到工作态。 */
    const uint8_t sequence[][2] = {
        {0x11, 0x80}, {0x11, 0x84}, {0x4a, 0x20}, {0x56, 0x01}, {0x5f, 0x80},
    };
    for (size_t i = 0; i < sizeof(sequence) / sizeof(sequence[0]); ++i) {
        reg_write(s_dev, sequence[i][0], sequence[i][1]);
    }
    vTaskDelay(pdMS_TO_TICKS(1));
    reg_write(s_dev, 0x5f, 0); /* 清配置位，参数此刻生效 */
    vTaskDelay(pdMS_TO_TICKS(10));
    reg_write(s_dev, 0x0f, 4); /* ±8 g，1024 LSB/g */
    reg_write(s_dev, 0x10, 0); /* 100 Hz */
    reg_write(s_dev, 0x11, 0x84);
}

bool motion_read(acceleration_t *out)
{
    uint8_t b[6];

    if (!reg_read_ok(1, b, 6)) {
        return false;
    }
    /* 先拼 int16 再右移：移位会把符号位一起带过来，正数才不会溢出成大负值。 */
    out->x = ((int16_t)((b[1] << 8) | b[0]) >> 2) / 1024.0f;
    out->y = ((int16_t)((b[3] << 8) | b[2]) >> 2) / 1024.0f;
    out->z = ((int16_t)((b[5] << 8) | b[4]) >> 2) / 1024.0f;
    return true;
}
