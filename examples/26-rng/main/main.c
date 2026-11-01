#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdlib.h>
#include <assert.h>
#include "esp_err.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_random.h"
#include "bootloader_random.h"
// 拒绝采样消除直接取模的偏差，bound 必须大于 0。
static uint32_t uniform(uint32_t bound)
{
    uint32_t limit=-bound%bound,r;
    do { r=esp_random(); } while(r<limit);
    return r%bound;
}
void app_main(void)
{
    // 本例独占内部 ADC 熵源；不要与 ADC、Wi-Fi、蓝牙示例同时运行。
    bootloader_random_enable();
    uint8_t bytes[16];
    esp_fill_random(bytes,sizeof(bytes));
    ESP_LOG_BUFFER_HEX("random_demo",bytes,sizeof(bytes)); // 仅演示字节，绝不能打印真实密钥。
    unsigned bins[6]={0};
    for(int i=0;i<6000;i++) {
        bins[uniform(6)]++;
        if(i%100==0) vTaskDelay(pdMS_TO_TICKS(1));
    }
    bootloader_random_disable(); // 停止内部熵源后，不再声称后续输出有同等熵保证。
    for(int i=0;i<6;i++) ESP_LOGI("dice","face=%d count=%u",i+1,bins[i]);
}
