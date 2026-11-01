/*
 * ST7789V SPI LCD 实现。
 *
 * 数据通路：DC 脚区分命令/数据 -> SPI2 发送 -> 屏内 GRAM。
 * 复位脚挂在 XL9555 扩展 IO 上，所以初始化顺序必须等到复位释放。
 */
#include "sdkconfig.h"

#include "driver/gpio.h"
#include "driver/spi_master.h"
#include "exio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lcd.h"

// ATK-MD0240 / ST7789V，竖屏 240x320；换屏不能只改分辨率就假定兼容。
static spi_device_handle_t s_spi;

static void transfer(int dc, const void *data, size_t n)
{
    gpio_set_level(CONFIG_LESSON_LCD_DC, dc);
    spi_transaction_t t = {.length = n * 8, .tx_buffer = data};
    spi_device_polling_transmit(s_spi, &t); // 返回后缓冲区才可复用。
}

static void command(uint8_t cmd, const void *data, size_t n)
{
    transfer(0, &cmd, 1);
    if (n) transfer(1, data, n);
}

void lcd_init(void)
{
    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << CONFIG_LESSON_LCD_DC,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,   // 外部电路已定型，不用内部上下拉
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,      // 输出脚不用中断
    };
    gpio_config(&config);

    spi_bus_config_t bus = {.mosi_io_num = CONFIG_LESSON_SPI_MOSI, .miso_io_num = -1,
        .sclk_io_num = CONFIG_LESSON_SPI_SCLK, .quadwp_io_num = -1, .quadhd_io_num = -1,
        .max_transfer_sz = 480};
    spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO);

    spi_device_interface_config_t dev = {.clock_speed_hz = 10000000, .mode = 0,
        .spics_io_num = CONFIG_LESSON_LCD_CS, .queue_size = 1};
    spi_bus_add_device(SPI2_HOST, &dev, &s_spi);

    // 硬复位：拉低 20 ms 后释放，再等 120 ms 让内部振荡器稳定。
    exio_output(0x0c00, 0x0800);
    vTaskDelay(pdMS_TO_TICKS(20));
    exio_output(0x0400, 0x0400);
    vTaskDelay(pdMS_TO_TICKS(120));

    command(0x11, NULL, 0); /* sleep out：退出休眠后必须等 120 ms 才能发后续命令 */
    vTaskDelay(pdMS_TO_TICKS(120));

    uint8_t format = 0x55, orientation = 0; /* 0x55 = 16 位/像素 RGB565 */
    command(0x3a, &format, 1);
    command(0x36, &orientation, 1);
    command(0x21, NULL, 0); /* 面板是常黑型，需打开反显 */
    command(0x29, NULL, 0); /* display on */
}

void lcd_fill(uint16_t rgb565)
{
    // 2Ah/2Bh 各收 4 字节：起始高/低、结束高/低。xs=0..239，ys=0x013f=319，正好整屏。
    // 240x2=480 字节是一行像素，正好塞满 max_transfer_sz，每行一次 polling 传输。
    const uint8_t xs[] = {0, 0, 0, 239}, ys[] = {0, 0, 1, 63};
    command(0x2a, xs, 4); /* column address set */
    command(0x2b, ys, 4); /* row address set */
    command(0x2c, NULL, 0); /* memory write */

    uint8_t row[480];
    for (int x = 0; x < 240; x++) {
        row[2 * x] = rgb565 >> 8;
        row[2 * x + 1] = rgb565 & 255; // 屏幕要求高字节先发送。
    }
    for (int y = 0; y < 320; y++) transfer(1, row, sizeof(row));
}
