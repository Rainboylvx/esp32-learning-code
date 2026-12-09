# 单文件工程：LED 的 GPIO 细节没有单独组件，
# 因此 main 直接依赖 GPIO 驱动、FreeRTOS 和 ESP Timer。
idf_component_register(SRCS "main.c"
                    INCLUDE_DIRS "."
                    PRIV_REQUIRES esp_driver_gpio freertos esp_timer)
