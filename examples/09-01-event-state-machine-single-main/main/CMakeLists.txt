# 单文件工程：按键消抖和模式状态机都内联在 main.c，
# 因此 main 直接依赖 GPIO 驱动、ESP Timer（只用到 esp_timer_get_time）和 FreeRTOS。
idf_component_register(SRCS "main.c"
                    INCLUDE_DIRS "."
                    PRIV_REQUIRES esp_driver_gpio esp_timer freertos)
