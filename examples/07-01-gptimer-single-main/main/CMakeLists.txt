# 单文件工程：LED 和 GPTimer 都内联在 main.c，
# 因此 main 直接依赖 GPIO 驱动、GPTimer 驱动、FreeRTOS 和 ESP Timer（只用到 esp_timer_get_time）。
idf_component_register(SRCS "main.c"
                    INCLUDE_DIRS "."
                    PRIV_REQUIRES esp_driver_gpio esp_driver_gptimer esp_timer freertos)
