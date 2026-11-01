/*
 * 21-rmt-ir-receive —— 用 RMT 接收头收到的脉冲宽度还原 NEC 按键码。
 *
 * 数据通路：红外解调头 -> RMT RX 通道 -> 接收完成回调（只送长度）
 *           -> 主循环 nec_decode() 校验并打印 address/command。
 */
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_timer.h"

#include "driver/rmt_rx.h"
#include "nec.h"

static QueueHandle_t s_done;
static rmt_symbol_word_t s_buffer[64]; /* 一帧 34 个符号，留余量给重复码与干扰。 */

static bool received(rmt_channel_handle_t channel, const rmt_rx_done_event_data_t *event, void *arg)
{
    (void)channel;
    (void)arg;
    BaseType_t wake = pdFALSE;
    size_t n = event->num_symbols;
    /* 只送长度；任务处理完再重新接收，因此硬件不会覆盖正在解码的缓冲区。 */
    xQueueSendFromISR(s_done, &n, &wake);
    return wake == pdTRUE;
}

void app_main(void)
{
    s_done = xQueueCreate(1, sizeof(size_t));

    rmt_channel_handle_t rx;
    rmt_new_rx_channel(&(rmt_rx_channel_config_t){
        .gpio_num = CONFIG_LESSON_IR_RX,
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = 1000000, /* 1 MHz = 1 tick 1 us，与 NEC 的微秒单位对齐。 */
        .mem_block_symbols = 64,
    }, &rx);
    rmt_rx_register_event_callbacks(rx, &(rmt_rx_event_callbacks_t){.on_recv_done = received}, NULL);
    rmt_enable(rx);

    /* 短于 100 us 的是载波噪声，长于 12 ms 的是空闲，都不进缓冲区。 */
    rmt_receive_config_t capture = {.signal_range_min_ns = 100000, .signal_range_max_ns = 12000000};
    uint8_t address = 0, command = 0;
    int64_t last = 0;
    bool have_last = false;

    while (1) {
        rmt_receive(rx, s_buffer, sizeof(s_buffer), &capture);
        size_t n;
        xQueueReceive(s_done, &n, portMAX_DELAY); /* 等待外部输入不消耗 CPU。 */
        uint8_t next_address, next_command;
        nec_result_t result = nec_decode(s_buffer, n, &next_address, &next_command);
        int64_t now = esp_timer_get_time();
        if (result == NEC_FRAME) {
            address = next_address;
            command = next_command;
            have_last = true;
            last = now;
            ESP_LOGI("nec", "address=0x%02x command=0x%02x", address, command);
        } else if (result == NEC_REPEAT && have_last && now - last < 200000) {
            /* 重复码不带地址和命令，只有紧跟在这 200 ms 内才认为是同一个键的长按。 */
            last = now;
            ESP_LOGI("nec", "repeat command=0x%02x", command);
        } else {
            ESP_LOGW("nec", "ignored symbols=%u", (unsigned)n);
        }
    }
}
