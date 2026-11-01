# BSP（板级支持包）：与具体开发板绑定的硬件细节集中在这里，
# 上层 main 只调用 led_* / key_*，不直接接触引脚号与 ISR 注册。
#   - LED/ : 板载用户 LED
#   - KEY/ : BOOT 按键（下降沿中断 -> 内部队列）
idf_component_register(SRCS "LED/led.c" "KEY/key.c"
                    INCLUDE_DIRS "LED" "KEY"
                    PRIV_REQUIRES esp_driver_gpio freertos)
