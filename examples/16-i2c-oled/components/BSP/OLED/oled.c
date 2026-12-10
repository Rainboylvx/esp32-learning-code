/*
 * SSD1306 OLED 实现：自制 3x5 字模、单色帧缓存和按页刷新。
 *
 * 数据通路：画进 s_frame -> oled_refresh() 只发送与上一次不同的页。
 */
#include "oled.h"

#include <math.h>
#include <string.h>

#include "driver/gpio.h"
#include "esp_check.h"
#include "exio.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

enum {
    PAGE_HEIGHT = 8,
    PAGE_COUNT = OLED_HEIGHT / PAGE_HEIGHT,
    I2C_TIMEOUT_MS = 50,
};

static i2c_master_dev_handle_t s_dev;
static uint8_t s_frame[OLED_WIDTH * PAGE_COUNT];
static uint8_t s_sent[sizeof(s_frame)];
static unsigned s_sent_pages;

// 自制 3x5 字模，每行 3 位，从最高行到最低行。要更大的字请用下面的 5x7 字模。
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

/* 5x7 字模：每个字符 7 行 x 5 列，'#' 点亮、'.' 熄灭，行优先存成一串 35 字符。
   索引顺序：'0'-'9'、'A'-'Z'、':'、'-'、'.'、'/'，最后一格给空格和未定义字符。 */
enum {
    FONT5X7_ROWS = 7,
    FONT5X7_COLUMNS = 5,
    FONT5X7_ADVANCE = 6,   // 5 列字身 + 1 列字距
    FONT5X7_BLANK = 40,
};

static const char s_font5x7[FONT5X7_BLANK + 1][FONT5X7_ROWS * FONT5X7_COLUMNS + 1] = {
    { ".###." "#...#" "#..##" "#.#.#" "##..#" "#...#" ".###." }, // 0
    { "..#.." ".##.." "..#.." "..#.." "..#.." "..#.." ".###." }, // 1
    { ".###." "#...#" "....#" "...#." "..#.." ".#..." "#####" }, // 2
    { "#####" "...#." "..#.." "...#." "....#" "#...#" ".###." }, // 3
    { "...#." "..##." ".#.#." "#..#." "#####" "...#." "...#." }, // 4
    { "#####" "#...." "####." "....#" "....#" "#...#" ".###." }, // 5
    { "..##." ".#..." "#...." "####." "#...#" "#...#" ".###." }, // 6
    { "#####" "....#" "...#." "..#.." ".#..." ".#..." ".#..." }, // 7
    { ".###." "#...#" "#...#" ".###." "#...#" "#...#" ".###." }, // 8
    { ".###." "#...#" "#...#" ".####" "....#" "...#." ".##.." }, // 9
    { ".###." "#...#" "#...#" "#####" "#...#" "#...#" "#...#" }, // A
    { "####." "#...#" "#...#" "####." "#...#" "#...#" "####." }, // B
    { ".###." "#...#" "#...." "#...." "#...." "#...#" ".###." }, // C
    { "####." "#...#" "#...#" "#...#" "#...#" "#...#" "####." }, // D
    { "#####" "#...." "#...." "####." "#...." "#...." "#####" }, // E
    { "#####" "#...." "#...." "####." "#...." "#...." "#...." }, // F
    { ".###." "#...#" "#...." "#.###" "#...#" "#...#" ".###." }, // G
    { "#...#" "#...#" "#...#" "#####" "#...#" "#...#" "#...#" }, // H
    { ".###." "..#.." "..#.." "..#.." "..#.." "..#.." ".###." }, // I
    { "..###" "...#." "...#." "...#." "...#." "#..#." ".##.." }, // J
    { "#...#" "#..#." "#.#.." "##..." "#.#.." "#..#." "#...#" }, // K
    { "#...." "#...." "#...." "#...." "#...." "#...." "#####" }, // L
    { "#...#" "##.##" "#.#.#" "#.#.#" "#...#" "#...#" "#...#" }, // M
    { "#...#" "#...#" "##..#" "#.#.#" "#..##" "#...#" "#...#" }, // N
    { ".###." "#...#" "#...#" "#...#" "#...#" "#...#" ".###." }, // O
    { "####." "#...#" "#...#" "####." "#...." "#...." "#...." }, // P
    { ".###." "#...#" "#...#" "#...#" "#.#.#" "#..#." ".##.#" }, // Q
    { "####." "#...#" "#...#" "####." "#.#.." "#..#." "#...#" }, // R
    { ".###." "#...#" "#...." ".###." "....#" "#...#" ".###." }, // S
    { "#####" "..#.." "..#.." "..#.." "..#.." "..#.." "..#.." }, // T
    { "#...#" "#...#" "#...#" "#...#" "#...#" "#...#" ".###." }, // U
    { "#...#" "#...#" "#...#" "#...#" "#...#" ".#.#." "..#.." }, // V
    { "#...#" "#...#" "#...#" "#.#.#" "#.#.#" "##.##" "#...#" }, // W
    { "#...#" "#...#" ".#.#." "..#.." ".#.#." "#...#" "#...#" }, // X
    { "#...#" "#...#" ".#.#." "..#.." "..#.." "..#.." "..#.." }, // Y
    { "#####" "....#" "...#." "..#.." ".#..." "#...." "#####" }, // Z
    { "....." "..#.." "..#.." "....." "..#.." "..#.." "....." }, // :
    { "....." "....." "....." "#####" "....." "....." "....." }, // -
    { "....." "....." "....." "....." "....." ".##.." ".##.." }, // .
    { "....#" "....#" "...#." "..#.." ".#..." "#...." "#...." }, // /
    { "....." "....." "....." "....." "....." "....." "....." }, // 空白占位
};

static int font5x7_slot(char c)
{
    if(c>='0' && c<='9') return c-'0';
    if(c>='A' && c<='Z') return 10 + c-'A';
    if(c==':') return 36;
    if(c=='-') return 37;
    if(c=='.') return 38;
    if(c=='/') return 39;
    return FONT5X7_BLANK; // 空格和其他本课未收录的字符一律画空白
}

static int text_length(const char *text)
{
    int length = 0;
    while(text[length]!='\0') length++;
    return length;
}

esp_err_t oled_open(i2c_master_bus_handle_t bus)
{
    return bus_device(bus, 0x3c, &s_dev);
}

esp_err_t oled_reset(void)
{
    s_sent_pages = 0;
#ifndef CONFIG_LESSON_OLED_SIMPLE
    // 教材 16 针 OLED：D/C 拉低选地址 0x3c；D2 与 D1 相连时不得驱动 GPIO6。
    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << CONFIG_LESSON_OLED_DC,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,   // 外部电路已定型，不用内部上下拉
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,      // 输出脚不用中断
    };
    ESP_RETURN_ON_ERROR(gpio_config(&config), "oled", "D/C setup");
    ESP_RETURN_ON_ERROR(gpio_set_level(CONFIG_LESSON_OLED_DC, 0), "oled", "D/C low");
    ESP_RETURN_ON_ERROR(gpio_set_direction(CONFIG_LESSON_OLED_D2, GPIO_MODE_INPUT),
                        "oled", "D2 input");
    ESP_RETURN_ON_ERROR(exio_output(0x20, 0), "oled", "reset low");
    vTaskDelay(pdMS_TO_TICKS(10));
    ESP_RETURN_ON_ERROR(exio_output(0x20, 0x20), "oled", "reset high");
#endif
    vTaskDelay(pdMS_TO_TICKS(100));

    // SSD1306 上电初始化序列：关屏 -> 时钟/复用率/偏移/起始行 -> 电荷泵 -> 寻址模式 -> 扫描方向...
    // 顺序不能打乱，0x8d 之后必须紧跟电荷泵使能位 0x14。
    const uint8_t init[] = {0x00,0xae,0xd5,0x80,0xa8,0x3f,0xd3,0,0x40,
        0x8d,0x14,0x20,0x02,0xa1,0xc8,0xda,0x12,0x81,0x7f,
        0xd9,0xf1,0xdb,0x40,0xa4,0xa6,0xaf};
    return i2c_master_transmit(s_dev, init, sizeof(init), I2C_TIMEOUT_MS);
}

void oled_clear(void) { memset(s_frame,0,sizeof(s_frame)); }

void oled_pixel(int pixel_x, int pixel_y, bool on)
{
    if (pixel_x < 0 || pixel_x >= OLED_WIDTH || pixel_y < 0 || pixel_y >= OLED_HEIGHT) {
        return;
    }
    size_t offset = (size_t)(pixel_y / PAGE_HEIGHT) * OLED_WIDTH + pixel_x;
    uint8_t mask = 1U << (pixel_y % PAGE_HEIGHT);
    if (on) {
        s_frame[offset] |= mask;
    } else {
        s_frame[offset] &= (uint8_t)~mask;
    }
}

void oled_text(int column, int page, const char *text)
{
    if(page<0 || page>=PAGE_COUNT || column<0) return;
    // column 是字符格，每格 4 像素，page 对应屏幕 8 行像素。
    while(*text && column<OLED_WIDTH/4) {
        uint16_t bits=glyph(*text++);
        for(int x=0;x<3;x++) {
            uint8_t v=0;
            for(int y=0;y<5;y++) if(bits & (1U<<(14-y*3-x))) v |= 1U<<y;
            s_frame[page*OLED_WIDTH+column*4+x]=v;
        }
        s_frame[page*OLED_WIDTH+column*4+3]=0; /* 第 4 列留空，作为字符间距 */
        column++;
    }
}

void oled_text_scaled(int origin_x, int origin_y, int scale, const char *text)
{
    if (origin_x < 0 || origin_y < 0 || origin_y >= OLED_HEIGHT ||
        scale < 1 || scale > OLED_HEIGHT / 5) {
        return;
    }
    for (; *text && origin_x < OLED_WIDTH; ++text, origin_x += 4 * scale) {
        uint16_t bits = glyph(*text);
        for (int row = 0; row < 5 * scale; ++row) {
            for (int column = 0; column < 4 * scale; ++column) {
                int glyph_column = column / scale;
                bool on = glyph_column < 3 && (bits & (1U << (14 - (row / scale) * 3 - glyph_column)));
                oled_pixel(origin_x + column, origin_y + row, on);
            }
        }
    }
}

// 文字实际占的宽度：最后一个字符后面不留字距，居中才不会偏。
int oled_text_scaled_width(int scale, const char *text)
{
    int length = text_length(text);
    if(length<=0 || scale<1) return 0;
    return (length * 4 - 1) * scale;
}

void oled_text_scaled_center(int origin_y, int scale, const char *text)
{
    int origin_x = (OLED_WIDTH - oled_text_scaled_width(scale, text)) / 2;
    oled_text_scaled(origin_x < 0 ? 0 : origin_x, origin_y, scale, text);
}

// 3x5 小字按字符格（4 像素）居中：column 是字符格下标。
void oled_text_center(int page, const char *text)
{
    int column = (OLED_WIDTH / 4 - text_length(text)) / 2;
    oled_text(column < 0 ? 0 : column, page, text);
}

void oled_text5x7(int origin_x, int origin_y, int scale, const char *text)
{
    if (origin_x < 0 || origin_y < 0 || origin_y >= OLED_HEIGHT || scale < 1) {
        return;
    }
    if (scale > OLED_HEIGHT / FONT5X7_ROWS) {
        scale = OLED_HEIGHT / FONT5X7_ROWS; // 7 行最多放大 9 倍，再大就超出屏幕
    }
    for (; *text && origin_x < OLED_WIDTH; ++text, origin_x += FONT5X7_ADVANCE * scale) {
        const char *rows = s_font5x7[font5x7_slot(*text)];
        for (int row = 0; row < FONT5X7_ROWS * scale; ++row) {
            const char *glyph_row = rows + (row / scale) * FONT5X7_COLUMNS;
            for (int column = 0; column < FONT5X7_ADVANCE * scale; ++column) {
                int glyph_column = column / scale;
                bool on = glyph_column < FONT5X7_COLUMNS && glyph_row[glyph_column] == '#';
                oled_pixel(origin_x + column, origin_y + row, on);
            }
        }
    }
}

int oled_text5x7_width(int scale, const char *text)
{
    int length = text_length(text);
    if(length<=0 || scale<1) return 0;
    return (length * FONT5X7_ADVANCE - 1) * scale;
}

void oled_text5x7_center(int origin_y, int scale, const char *text)
{
    int origin_x = (OLED_WIDTH - oled_text5x7_width(scale, text)) / 2;
    oled_text5x7(origin_x < 0 ? 0 : origin_x, origin_y, scale, text);
}

void oled_hline(int x_start, int x_end, int y, bool on)
{
    if (x_start > x_end) {
        int swap = x_start;
        x_start = x_end;
        x_end = swap;
    }
    for (int x = x_start; x <= x_end; ++x) {
        oled_pixel(x, y, on);
    }
}

// 中点画圆只算一个八分圆弧，其余七个弧靠八向对称补齐，全程只用整数。
static void draw_circle_octants(int center_x, int center_y, int x, int y, bool on)
{
    oled_pixel(center_x + x, center_y + y, on);
    oled_pixel(center_x - x, center_y + y, on);
    oled_pixel(center_x + x, center_y - y, on);
    oled_pixel(center_x - x, center_y - y, on);
    oled_pixel(center_x + y, center_y + x, on);
    oled_pixel(center_x - y, center_y + x, on);
    oled_pixel(center_x + y, center_y - x, on);
    oled_pixel(center_x - y, center_y - x, on);
}

void oled_circle(int center_x, int center_y, int radius, bool on)
{
    if (radius < 1) {
        oled_pixel(center_x, center_y, on);
        return;
    }
    for (int x = radius, y = 0, error = 1 - radius; x >= y; ++y) {
        draw_circle_octants(center_x, center_y, x, y, on);
        if (error < 0) {
            error += 2 * y + 1;
        } else {
            --x;
            error += 2 * (y - x) + 1;
        }
    }
}

void oled_disc(int center_x, int center_y, int radius, bool on)
{
    if (radius < 0) {
        return;
    }
    // dy 从圆心向外走，能用上一行的最右列继续向右收敛，不必每行重算平方根。
    int span = radius;
    for (int dy = 0; dy <= radius; ++dy) {
        while (span > 0 && span * span + dy * dy > radius * radius) {
            --span;
        }
        oled_hline(center_x - span, center_x + span, center_y - dy, on);
        oled_hline(center_x - span, center_x + span, center_y + dy, on);
    }
}

void oled_arc(int center_x, int center_y, int radius, int from_degree, int to_degree, bool on)
{
    if (radius < 0) {
        return;
    }
    if (from_degree > to_degree) {
        int swap = from_degree;
        from_degree = to_degree;
        to_degree = swap;
    }
    // 屏幕 y 轴向下，所以 sin 为正的方向就是“下方”；90° 是正下方，180° 是正左方。
    for (int degree = from_degree; degree <= to_degree; ++degree) {
        float radians = (float)degree * 0.017453292f;
        int x = center_x + (int)lroundf((float)radius * cosf(radians));
        int y = center_y + (int)lroundf((float)radius * sinf(radians));
        oled_pixel(x, y, on);
    }
}

esp_err_t oled_refresh(void)
{
    for (int page = 0; page < PAGE_COUNT; ++page) {
        unsigned page_mask = 1U << page;
        const uint8_t *pixels = s_frame + page * OLED_WIDTH;
        uint8_t *last = s_sent + page * OLED_WIDTH;
        if ((s_sent_pages & page_mask) && memcmp(last, pixels, OLED_WIDTH) == 0) {
            continue;
        }

        const uint8_t address[] = {0x00, 0xb0 | page, 0x00, 0x10};
        uint8_t packet[1 + OLED_WIDTH] = {0x40};
        memcpy(packet + 1, pixels, OLED_WIDTH);
        ESP_RETURN_ON_ERROR(i2c_master_transmit(s_dev, address, sizeof(address), I2C_TIMEOUT_MS),
                            "oled", "page %d address", page);
        ESP_RETURN_ON_ERROR(i2c_master_transmit(s_dev, packet, sizeof(packet), I2C_TIMEOUT_MS),
                            "oled", "page %d data", page);
        memcpy(last, pixels, OLED_WIDTH);
        s_sent_pages |= page_mask;
    }
    return ESP_OK;
}
