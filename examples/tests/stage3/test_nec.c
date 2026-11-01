#include <assert.h>
#include <stdio.h>
#include "nec.h"
int main(void)
{
    rmt_symbol_word_t frame[34];
    assert(nec_encode(0,0x45,frame)==34);
    assert(frame[0].duration0==9000 && frame[0].duration1==4500);
    // 独立检查已知四字节：00 FF 45 BA，逐字节 LSB first。
    uint8_t expected[]={0,255,0x45,0xba};
    for(int bit=0;bit<32;bit++)
        assert(frame[bit+1].duration1 == ((expected[bit/8]>>(bit%8)&1) ? 1690 : 560));
    // 接收头反相后的包络才是 RX 解码器输入。
    for(int i=0;i<34;i++) {frame[i].level0=0;frame[i].level1=1;}
    uint8_t address=99,command=99;
    assert(nec_decode(frame,34,&address,&command)==NEC_FRAME);
    assert(address==0 && command==0x45);
    assert(nec_decode(frame,33,&address,&command)==NEC_INVALID);
    frame[9].duration1=560; // 破坏地址反码。
    assert(nec_decode(frame,34,&address,&command)==NEC_INVALID);
    frame[9].duration1=1690;
    frame[2].duration0=100; // 不合法短 mark。
    assert(nec_decode(frame,34,&address,&command)==NEC_INVALID);
    frame[2].duration0=560;
    frame[33].duration0=0;
    assert(nec_decode(frame,34,&address,&command)==NEC_INVALID);
    frame[0].duration1=2250;
    assert(nec_decode(frame,2,&address,&command)==NEC_REPEAT);
    frame[0].level0=1;
    assert(nec_decode(frame,2,&address,&command)==NEC_INVALID);
    assert(nec_decode(frame,0,&address,&command)==NEC_INVALID);
    puts("NEC: known frame, bit order, polarity, truncation, inverse, timing, repeat PASS");
}
