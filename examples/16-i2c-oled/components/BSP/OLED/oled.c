/*
 * SSD1306 OLED 实现：自制 3x5 字模 + 单色帧缓存，整帧 I2C 推送。
 *
 * 数据通路：oled_text() 画进 s_frame -> oled_refresh() 按 8 页逐页送到 0x3c。
 */
#include "oled.h"

#include <string.h>

#include "driver/gpio.h"
#include "exio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

static i2c_master_dev_handle_t s_dev;
static uint8_t s_frame[1024];

// 自制 3x5 字模，每行 3 位，从最高行到最低行。放大为 6x10 不适合 8 像素页，故用原尺寸。
static const uint16_t digits[] = {0x7b6f,0x2492,0x73e7,0x73cf,0x5bc9,0x79cf,0x79ef,0x7249,0x7bef,0x7bcf};
static const uint16_t letters[] = {
 0x2bed,0x6bae,0x7927,0x6b6e,0x79a7,0x79a4,0x796f,0x5bed,0x7497,
 0x124e,0x5bad,0x4927,0x5fed,0x5ffd,0x7b6f,0x7be4,0x7b7b,0x7bad,
 0x79cf,0x7492,0x5b6f,0x5b6a,0x5bfd,0x5aad,0x5a92,0x72a7};

static uint16_t glyph(char c)
{
    if(c>='0' && c<='9') return digits[c-'0'];
    if(c>='A' && c<='Z') return letters[c-'A'];
    if(c=='.') return 2;
    if(c=='-') return 0x1c0;
    if(c==':') return 0x410;
    if(c=='/') return 0x12a4;
    return 0; // 本课仅提供数字、大写英文字母和少量符号。
}

static void command(uint8_t value)
{
    uint8_t packet[] = {0x00, value}; // Co=0, D/C#=0：后面是命令。
    i2c_master_transmit(s_dev, packet, 2, 50);
}

void oled_open(i2c_master_bus_handle_t bus) { bus_device(bus, 0x3c, &s_dev); }

void oled_reset(void)
{
#ifndef CONFIG_LESSON_OLED_SIMPLE
    // 教材 16 针 OLED：D/C 拉低选地址 0x3c；D2 与 D1 相连时不得驱动 GPIO6。
    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << CONFIG_LESSON_OLED_DC,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,   // 外部电路已定型，不用内部上下拉
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,      // 输出脚不用中断
    };
    gpio_config(&config);
    gpio_set_level(CONFIG_LESSON_OLED_DC, 0);
    gpio_set_direction(CONFIG_LESSON_OLED_D2, GPIO_MODE_INPUT);
    exio_output(0x20, 0);
    vTaskDelay(pdMS_TO_TICKS(10));
    exio_output(0x20, 0x20);
#endif
    vTaskDelay(pdMS_TO_TICKS(100));

    // SSD1306 上电初始化序列：关屏 -> 时钟/复用率/偏移/起始行 -> 电荷泵 -> 寻址模式 -> 扫描方向...
    // 顺序不能打乱，0x8d 之后必须紧跟电荷泵使能位 0x14。
    const uint8_t init[] = {0xae,0xd5,0x80,0xa8,0x3f,0xd3,0,0x40,
        0x8d,0x14,0x20,0x02,0xa1,0xc8,0xda,0x12,0x81,0x7f,
        0xd9,0xf1,0xdb,0x40,0xa4,0xa6,0xaf};
    for(size_t i=0;i<sizeof(init);++i) command(init[i]);
}

void oled_clear(void) { memset(s_frame,0,sizeof(s_frame)); }

void oled_text(int column, int page, const char *text)
{
    if(page<0 || page>=8 || column<0) return;
    // column 是字符格，每格 4 像素，page 对应屏幕 8 行像素。
    while(*text && column<32) {
        uint16_t bits=glyph(*text++);
        for(int x=0;x<3;x++) {
            uint8_t v=0;
            for(int y=0;y<5;y++) if(bits & (1U<<(14-y*3-x))) v |= 1U<<y;
            s_frame[page*128+column*4+x]=v;
        }
        s_frame[page*128+column*4+3]=0; /* 第 4 列留空，作为字符间距 */
        column++;
    }
}

void oled_refresh(void)
{
    // RAM 中完成绘图后才传屏；不会先把清空画面显示出来。
    for(int page=0;page<8;page++) {
        command(0xb0 + page); /* 页地址，随后是列地址低/高 4 位，从列 0 开始写 */
        command(0);
        command(0x10);
        uint8_t packet[129]={0x40}; // D/C#=1：显示数据。
        memcpy(packet+1,s_frame+page*128,128);
        i2c_master_transmit(s_dev,packet,sizeof(packet),50);
    }
}
