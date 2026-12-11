# 单文件工程：LEDC 配置、硬件渐变、按键消抖都内联在 main.c，
# 因此 main 直接依赖 LEDC、GPIO 驱动、ESP Timer 和 FreeRTOS。
idf_component_register(SRCS "main.c"
                    INCLUDE_DIRS "."
                    PRIV_REQUIRES esp_driver_ledc esp_driver_gpio esp_timer freertos)
