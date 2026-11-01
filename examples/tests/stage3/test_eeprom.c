#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "eeprom.h"
static uint8_t memory[256];
static int writes,probes,busy,stuck;
static unsigned starts[8],lengths[8];
int bus_device(void *bus,uint8_t address,void **dev)
{ assert(address==0x50);*dev=bus;return 0; }
int reg_read(void *dev,uint8_t address,void *out,size_t n)
{ (void)dev;memcpy(out,memory+address,n);return 0; }
int i2c_master_transmit(void *dev,const uint8_t *p,size_t n,int timeout)
{
    (void)dev;assert(timeout>0);
    starts[writes]=p[0];lengths[writes]=n-1;writes++;
    // 模拟真实页回绕；错误的跨页驱动会损坏前页数据，读回比较会失败。
    unsigned base=p[0]&~7U;
    for(size_t i=1;i<n;i++) memory[base+((p[0]+i-1)&7)]=p[i];
    busy=2;return 0;
}
int i2c_master_probe(void *bus,uint16_t address,int timeout)
{
    (void)bus;(void)timeout;assert(address==0x50);probes++;
    if(stuck) return ESP_FAIL;
    return busy-- > 0 ? ESP_FAIL : ESP_OK;
}
void vTaskDelay(int ticks) { assert(ticks>0); }
int main(void)
{
    assert(eeprom_open((void *)1)==0);
    uint8_t input[15],output[15];
    for(int i=0;i<15;i++) input[i]=i+1;
    memset(memory,0xa5,sizeof(memory));
    assert(eeprom_write(6,input,15)==0);
    assert(writes==3 && starts[0]==6 && lengths[0]==2);
    assert(starts[1]==8 && lengths[1]==8 && starts[2]==16 && lengths[2]==5);
    assert(eeprom_read(6,output,15)==0 && !memcmp(input,output,15));
    assert(memory[5]==0xa5 && memory[21]==0xa5); // 邻接数据不能被破坏。
    int before=writes;
    assert(eeprom_write(250,input,15)==ESP_ERR_INVALID_ARG && writes==before);
    assert(eeprom_read(256,output,1)==ESP_ERR_INVALID_ARG);
    stuck=1;probes=0;
    assert(eeprom_write(0,input,1)!=ESP_OK && probes==10); // 忙状态有界退出。
    puts("EEPROM: page wrap emulator, boundaries, readback, ACK timeout PASS");
}
