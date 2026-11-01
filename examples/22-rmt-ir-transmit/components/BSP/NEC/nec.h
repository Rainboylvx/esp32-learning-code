/*
 * NEC 红外协议：把 RMT 符号序列编码成帧 / 从脉冲宽度还原按键码。
 *
 * 单位统一为微秒，符号里 level=1 表示红外载波点亮。
 * 接收端经过解调头，极性相反：低电平表示载波存在。
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

#include "driver/rmt_types.h"

typedef enum { NEC_INVALID, NEC_FRAME, NEC_REPEAT } nec_result_t;

/* 一帧固定 34 个符号：引导码 + 32 个数据位 + 结束位。 */
#define NEC_FRAME_SYMBOLS 34

size_t nec_encode(uint8_t address, uint8_t command, rmt_symbol_word_t *out);
nec_result_t nec_decode(const rmt_symbol_word_t *symbols, size_t n, uint8_t *address, uint8_t *command);
