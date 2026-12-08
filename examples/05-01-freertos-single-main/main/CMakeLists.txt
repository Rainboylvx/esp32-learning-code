# 单文件工程：KEY/LED 的 GPIO 细节没有单独组件，
# 因此 main 直接依赖 GPIO 驱动和 FreeRTOS。
idf_component_register(SRCS "main.c"
                    INCLUDE_DIRS "."
                    PRIV_REQUIRES esp_driver_gpio freertos)
