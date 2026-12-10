# 单文件工程：LEDC 配置和呼吸循环都在 main.c，
# 因此 main 直接依赖 LEDC 驱动、GPIO 驱动、ESP Timer（只用到 esp_timer_get_time）
# 和 FreeRTOS（vTaskDelay）。
idf_component_register(SRCS "main.c"
                    INCLUDE_DIRS "."
                    PRIV_REQUIRES esp_driver_ledc esp_driver_gpio esp_timer freertos)
