# 单文件工程：软件 PWM 的定时器、槽状态和 GPIO 输出都内联在 main.c，
# 因此 main 直接依赖 GPIO 驱动、GPTimer 驱动和 FreeRTOS（临界区与延时）。
idf_component_register(SRCS "main.c"
                    INCLUDE_DIRS "."
                    PRIV_REQUIRES esp_driver_gpio esp_driver_gptimer freertos)
