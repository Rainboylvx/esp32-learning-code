/*
 * 22-rmt-ir-transmit —— 按 NEC 协议编码并用 38 kHz 载波发出红外遥控命令。
 *
 * 数据通路：nec_encode() 生成 34 个符号 -> copy encoder 原样搬运
 *           -> RMT TX 通道叠加 38 kHz 载波 -> 红外发射管。
 */
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#include "driver/rmt_encoder.h"
#include "driver/rmt_tx.h"
#include "nec.h"

void app_main(void)
{
    rmt_channel_handle_t tx;
    rmt_new_tx_channel(&(rmt_tx_channel_config_t){
        .gpio_num = CONFIG_LESSON_IR_TX,
        .clk_src = RMT_CLK_SRC_DEFAULT,
        .resolution_hz = 1000000, /* 1 MHz = 1 tick 1 us，与 NEC 的微秒单位对齐。 */
        .mem_block_symbols = 64,
        .trans_queue_depth = 1,
    }, &tx);

    /* 38 kHz 是红外遥控的标准载波频率，占空比 1/3 对应发射管的常见驱动方式。 */
    rmt_apply_carrier(tx, &(rmt_carrier_config_t){.frequency_hz = 38000, .duty_cycle = 0.333f});

    rmt_encoder_handle_t encoder;
    rmt_new_copy_encoder(&(rmt_copy_encoder_config_t){}, &encoder);
    rmt_enable(tx);

    rmt_symbol_word_t frame[NEC_FRAME_SYMBOLS];
    size_t n = nec_encode(0x00, 0x45, frame);
    rmt_transmit_config_t send = {.loop_count = 0};

    while (1) {
        rmt_transmit(tx, encoder, frame, n * sizeof(frame[0]), &send);
        rmt_tx_wait_all_done(tx, 100); /* 完成前不能改写 frame。 */
        ESP_LOGI("ir_tx", "sent NEC address=00 command=45");
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}
