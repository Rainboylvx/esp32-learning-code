/*
 * 单总线（1-Wire）BSP：DS18B20 的复位、读写时序与 CRC 校验。
 *
 * 数据通路：ds_read() 发「Skip ROM + 启动转换」-> 等 750 ms
 *           -> 「Skip ROM + 读暂存器」-> 9 字节 + CRC 校验 -> 摄氏度。
 *
 * 位时序由微秒级延时拼出来，临界区挡住任务切换，否则延时会被人为拉长。
 */
#include "sdkconfig.h"
#include "onewire.h"

#include "driver/gpio.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define DQ CONFIG_LESSON_ONEWIRE

static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;

void ds_init(void)
{
    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << DQ,
        .mode = GPIO_MODE_INPUT_OUTPUT_OD, /* 开漏：写 1 表示释放总线，靠外部 4.7k 拉高。 */
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,     // 单总线靠主动采样，不用边沿中断
    };
    gpio_config(&config);
    gpio_set_level(DQ, 1);
}

/* 复位脉冲：主机拉低 480 us，释放后 15~60 us 内从机会拉低 60~240 us 作为应答。 */
static bool reset(void)
{
    gpio_set_level(DQ, 0);
    esp_rom_delay_us(480);
    portENTER_CRITICAL(&s_lock);
    gpio_set_level(DQ, 1);
    esp_rom_delay_us(70); /* 落在从机应答脉冲的中间，此时采样一定能读到低电平。 */
    bool present = !gpio_get_level(DQ);
    portEXIT_CRITICAL(&s_lock);
    esp_rom_delay_us(410); /* 补满 480 us 的应答时隙，让总线回到空闲。 */
    return present && gpio_get_level(DQ); /* 排除总线一直短路到地。 */
}

static void write_byte(uint8_t value)
{
    for (int bit = 0; bit < 8; bit++) {
        /* 1-Wire 写位：先拉低 1~15 us 起始，写 1 要在这 15 us 内释放，写 0 保持低 60 us。 */
        portENTER_CRITICAL(&s_lock);
        gpio_set_level(DQ, 0);
        esp_rom_delay_us(value & 1 ? 6 : 60);
        gpio_set_level(DQ, 1);
        esp_rom_delay_us(value & 1 ? 64 : 10);
        portEXIT_CRITICAL(&s_lock);
        value >>= 1;
    }
}

static uint8_t read_byte(void)
{
    uint8_t value = 0;
    for (int bit = 0; bit < 8; bit++) {
        /* 主机拉低至少 1 us 发起读时隙，15 us 内采样；从机只在这段时间驱动总线。 */
        portENTER_CRITICAL(&s_lock);
        gpio_set_level(DQ, 0);
        esp_rom_delay_us(3);
        gpio_set_level(DQ, 1);
        esp_rom_delay_us(10);
        if (gpio_get_level(DQ)) value |= 1U << bit;
        esp_rom_delay_us(57); /* 补满 60 us 的读时隙。 */
        portEXIT_CRITICAL(&s_lock);
    }
    return value;
}

uint8_t ds_crc(const uint8_t *bytes, int n)
{
    uint8_t crc = 0;
    while (n--) {
        uint8_t value = *bytes++;
        for (int i = 0; i < 8; i++) {
            uint8_t mix = (crc ^ value) & 1;
            crc >>= 1;
            if (mix) crc ^= 0x8c; /* Dallas/Maxim CRC-8，低位优先。 */
            value >>= 1;
        }
    }
    return crc;
}

esp_err_t ds_read(float *celsius)
{
    if (!reset()) return ESP_ERR_NOT_FOUND;
    write_byte(0xcc); /* Skip ROM：总线上只有一片，不必枚举 ROM 码。 */
    write_byte(0x44); /* Convert T：启动一次转换。 */
    vTaskDelay(pdMS_TO_TICKS(750)); /* 12 位转换最大等待时间；此时不关闭中断。 */

    if (!reset()) return ESP_ERR_NOT_FOUND;
    write_byte(0xcc);
    write_byte(0xbe); /* Read Scratchpad：接下来按序读出 9 个字节。 */
    uint8_t b[9];
    for (int i = 0; i < 9; i++) b[i] = read_byte();

    if (ds_crc(b, 8) != b[8]) return ESP_ERR_INVALID_CRC;
    /* DS18B20 的保留字节应为 0xff、0x0c、0x10，排除全 0 假数据。 */
    if (b[5] != 0xff || b[6] != 0x0c || b[7] != 0x10) return ESP_ERR_INVALID_RESPONSE;
    float next = (int16_t)((b[1] << 8) | b[0]) / 16.0f; /* 12 位分辨率，最低位等于 1/16 ℃。 */
    if (next < -55 || next > 125) return ESP_ERR_INVALID_RESPONSE; /* 器件量程之外。 */

    *celsius = next;
    return ESP_OK;
}
