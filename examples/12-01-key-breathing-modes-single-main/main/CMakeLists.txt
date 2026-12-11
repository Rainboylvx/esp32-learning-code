# 单文件工程：按键消抖、LEDC 输出、状态机与队列启动都内联在 main.c，
# 因此 main 直接依赖 LEDC、GPIO 驱动、ESP Timer 和 FreeRTOS（含队列）。
idf_component_register(SRCS "main.c"
                    INCLUDE_DIRS "."
                    PRIV_REQUIRES esp_driver_ledc esp_driver_gpio esp_timer freertos)
