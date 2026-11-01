/*
 * NEC 红外协议：编码与解码共用同一套时序常量。
 *
 * 一帧 = 9 ms 引导高 + 4.5 ms 引导低，随后 32 位（低位先发），
 * 每位 560 us 高 + 560 us 低表示 0、+1690 us 低表示 1，末尾 560 us 结束位。
 * 长按不发整帧，只重发 9 ms + 2.25 ms + 560 us 的重复码。
 */
#include "nec.h"

/* 实测脉冲受载波与解调头影响总有偏差，±25% 是 NEC 常用的容忍窗口。 */
static bool near(unsigned actual, unsigned expected)
{
    return actual >= expected * 3 / 4 && actual <= expected * 5 / 4;
}

size_t nec_encode(uint8_t address, uint8_t command, rmt_symbol_word_t *out)
{
    uint8_t b[] = {address, (uint8_t)~address, command, (uint8_t)~command}; /* 后两字节是反码校验 */
    out[0] = (rmt_symbol_word_t){.level0 = 1, .duration0 = 9000, .level1 = 0, .duration1 = 4500};
    for (int bit = 0; bit < 32; bit++)
        out[bit + 1] = (rmt_symbol_word_t){.level0 = 1, .duration0 = 560, .level1 = 0,
            .duration1 = (b[bit / 8] & (1U << (bit % 8))) ? 1690 : 560}; /* 低位先发 */
    out[33] = (rmt_symbol_word_t){.level0 = 1, .duration0 = 560, .level1 = 0, .duration1 = 1000};
    return NEC_FRAME_SYMBOLS;
}

nec_result_t nec_decode(const rmt_symbol_word_t *s, size_t n, uint8_t *address, uint8_t *command)
{
    /* 解调接收头输出低电平表示红外载波存在，极性与发射端相反。 */
    if (n < 2 || s[0].level0 != 0 || s[0].level1 != 1 || !near(s[0].duration0, 9000))
        return NEC_INVALID;
    /* 引导低电平是 2.25 ms 而非 4.5 ms，说明这是长按重复码。 */
    if (near(s[0].duration1, 2250))
        return s[1].level0 == 0 && near(s[1].duration0, 560) ? NEC_REPEAT : NEC_INVALID;
    if (n < NEC_FRAME_SYMBOLS || !near(s[0].duration1, 4500)) return NEC_INVALID;

    uint8_t b[4] = {0};
    for (int bit = 0; bit < 32; bit++) {
        rmt_symbol_word_t v = s[bit + 1];
        if (v.level0 != 0 || v.level1 != 1 || !near(v.duration0, 560)) return NEC_INVALID;
        if (near(v.duration1, 1690)) b[bit / 8] |= 1U << (bit % 8);
        else if (!near(v.duration1, 560)) return NEC_INVALID;
    }
    if (s[33].level0 != 0 || !near(s[33].duration0, 560)) return NEC_INVALID;
    /* 地址与命令的反码必须逐位互补，否则是噪声凑出的伪帧。 */
    if ((uint8_t)(b[0] ^ b[1]) != 255 || (uint8_t)(b[2] ^ b[3]) != 255) return NEC_INVALID;
    *address = b[0];
    *command = b[2];
    return NEC_FRAME;
}
