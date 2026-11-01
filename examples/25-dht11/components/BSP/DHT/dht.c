/*
 * DHT11 BSP：类单总线协议，靠主机起始信号 + 40 位脉宽编码取温湿度。
 *
 * 数据通路：dht_read() 拉低 20 ms 起始 -> 从机回 80 us 低/80 us 高前导
 *           -> 40 位（高电平 26~28 us 为 0、70 us 为 1）-> 校验和 + 换算。
 *
 * 临界区挡住任务切换，否则 esp_rom_delay_us 之间的间隙会被人为拉长、位判错。
 */
#include "sdkconfig.h"
#include "dht.h"

#include "driver/gpio.h"
#include "esp_rom_sys.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define DQ CONFIG_LESSON_ONEWIRE

static portMUX_TYPE s_lock = portMUX_INITIALIZER_UNLOCKED;

void dht_init(void)
{
    const gpio_config_t config = {
        .pin_bit_mask = 1ULL << DQ,
        .mode = GPIO_MODE_INPUT_OUTPUT_OD, /* 开漏：写 1 表示释放总线，靠外部上拉拉高。 */
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,     // 单总线靠主动采样，不用边沿中断
    };
    gpio_config(&config);
    gpio_set_level(DQ, 1);
}

/* 记录当前电平维持了多少微秒；每一步都有上限，断线不会永久卡死。 */
static int pulse(int level, int max_us)
{
    int t = 0;
    while (gpio_get_level(DQ) == level) {
        if (t >= max_us) return -1;
        esp_rom_delay_us(1);
        t++;
    }
    return t;
}

esp_err_t dht_read(float *temperature, float *humidity)
{
    uint8_t b[5] = {0};
    gpio_set_level(DQ, 0);
    vTaskDelay(pdMS_TO_TICKS(20)); /* 主机起始信号至少 18 ms，任务可让出 CPU。 */

    bool ok = true;
    portENTER_CRITICAL(&s_lock);
    gpio_set_level(DQ, 1);
    /* 先等响应低电平，再跳过约 80 us 低、80 us 高的响应前导。 */
    if (pulse(1, 100) < 0 || pulse(0, 100) < 0 || pulse(1, 100) < 0) ok = false;
    for (int bit = 0; ok && bit < 40; bit++) {
        if (pulse(0, 100) < 0) {
            ok = false;
            break;
        }
        int high = pulse(1, 100);
        if (high < 0) {
            ok = false;
            break;
        }
        /* 0 位高电平约 27 us、1 位约 70 us，取 40 us 为分界。 */
        b[bit / 8] = (b[bit / 8] << 1) | (high > 40);
    }
    portEXIT_CRITICAL(&s_lock); /* 包括失败路径，也必须离开临界区。 */

    if (!ok) return ESP_ERR_TIMEOUT;
    if ((uint8_t)(b[0] + b[1] + b[2] + b[3]) != b[4]) return ESP_ERR_INVALID_CRC;

    /* DHT11 整数版：b[0] 湿度整数、b[2] 温度整数，b[1]/b[3] 是分辨率扩展位。 */
    float h = b[0] + b[1] * 0.1f;
    float t = (b[2] & 0x7f) + b[3] * 0.1f;
    if (b[2] & 0x80) t = -t; /* bit7 是符号位。 */
    if (h > 100 || t < 0 || t > 50) return ESP_ERR_INVALID_RESPONSE; /* 器件量程之外。 */

    *humidity = h;
    *temperature = t; /* 校验成功之后才更新调用者的数据。 */
    return ESP_OK;
}
